#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <atomic>
#include <algorithm>
#include <cmath>

// Resultado da analise: valores sugeridos (id sem prefixo de canal) + explicacao em texto.
struct Suggestion
{
    bool valid = false;
    std::vector<std::pair<juce::String, float>> values;
    juce::StringArray lines;
};

// Escuta a entrada de um canal, mede o espectro da voz (bandas de 1/3 de oitava) e sugere ajustes.
// O audio thread so escreve numa fila (lock-free); toda a conta (FFT) roda na thread da interface.
class VoiceAnalyzer
{
public:
    static constexpr int NB = 23, fftOrder = 11, fftSize = 1 << fftOrder, hopSize = fftSize / 2;

    static const std::array<float, NB>& centers()
    {
        static const std::array<float, NB> c = { 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500 };
        return c;
    }
    // Curva de referencia (dB em relacao a 1 kHz) tipica de voz falada/cantada. E uma aproximacao, nao uma regra.
    static const std::array<float, NB>& target()
    {
        static const std::array<float, NB> t = { -14, -9, -6, -3, -1.5f, 0, 0, 0.5f, 0.5f, 0.5f, 0, 0, -1.5f, -3, -4.5f, -5.5f, -6.5f, -8, -9.5f, -11, -13, -15, -18 };
        return t;
    }

    VoiceAnalyzer() : fft (fftOrder), fifo (1 << 15), ring ((size_t) (1 << 15), 0.f), window ((size_t) fftSize), fftData ((size_t) fftSize * 2, 0.f)
    {
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.f * juce::MathConstants<float>::pi * (float) i / (float) fftSize);
        for (float w : window) wsq += (double) w * w;
        prepare (44100.0);
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double binHz = sr / fftSize, k = std::pow (2.0, 1.0 / 6.0);
        for (int b = 0; b < NB; ++b)
        {
            lo[(size_t) b] = juce::jlimit (1, fftSize / 2, (int) std::ceil (centers()[(size_t) b] / k / binHz));
            hi[(size_t) b] = juce::jlimit (lo[(size_t) b] + 1, fftSize / 2, (int) std::ceil (centers()[(size_t) b] * k / binHz));
        }
    }

    bool isRunning() const { return running.load(); }

    void start()
    {
        running.store (false);
        fifo.reset(); acc.clear();
        sumPow.fill (0.0); voiced = 0; total = 0; clipSamples = 0; peakAbs = 0.f; sibMax = 0.0; sibSum = 0.0;
        silentRms.clear(); voicedRms.clear();
        running.store (true);
    }
    void stop() { running.store (false); poll(); }

    // thread de audio
    void pushStereo (const float* L, const float* R, int n)
    {
        if (! running.load (std::memory_order_relaxed)) return;
        int s1, z1, s2, z2;
        fifo.prepareToWrite (n, s1, z1, s2, z2);
        for (int i = 0; i < z1; ++i) ring[(size_t) (s1 + i)] = 0.5f * (L[i] + R[i]);
        for (int i = 0; i < z2; ++i) ring[(size_t) (s2 + i)] = 0.5f * (L[z1 + i] + R[z1 + i]);
        fifo.finishedWrite (z1 + z2);
    }

    // thread da interface
    void poll()
    {
        const int ready = fifo.getNumReady();
        if (ready > 0)
        {
            int s1, z1, s2, z2;
            fifo.prepareToRead (ready, s1, z1, s2, z2);
            acc.insert (acc.end(), ring.begin() + s1, ring.begin() + s1 + z1);
            acc.insert (acc.end(), ring.begin() + s2, ring.begin() + s2 + z2);
            fifo.finishedRead (z1 + z2);
        }
        while ((int) acc.size() >= fftSize)
        {
            processFrame (acc.data());
            acc.erase (acc.begin(), acc.begin() + hopSize);
        }
    }

    int voicedFrames() const { return voiced; }

    // curvas para o grafico (medida alinhada a referencia em 400 Hz - 2 kHz)
    bool getCurves (std::array<float, NB>& meas, std::array<float, NB>& tgt) const
    {
        if (voiced < 8) return false;
        std::array<float, NB> raw; rawDb (raw);
        double off = 0; int n = 0;
        for (int b = 7; b <= 14; ++b) { off += raw[(size_t) b] - target()[(size_t) b]; ++n; }
        off /= n;
        for (int b = 0; b < NB; ++b) { meas[(size_t) b] = raw[(size_t) b] - (float) off; tgt[(size_t) b] = target()[(size_t) b]; }
        return true;
    }

    Suggestion analyse() const
    {
        Suggestion s;
        if (voiced < 30)
        {
            s.lines.add ("Pouca voz detectada (" + juce::String (voiced) + " trechos). Fale ou cante por uns 10 segundos, no volume normal da gravacao, e tente de novo.");
            return s;
        }
        std::array<float, NB> meas, tgt, raw, dev;
        getCurves (meas, tgt); rawDb (raw);
        for (int b = 0; b < NB; ++b) dev[(size_t) b] = meas[(size_t) b] - tgt[(size_t) b];
        auto r1 = [] (float v) { return std::round (v * 10.f) / 10.f; };
        auto sgn = [] (float v) { return (v >= 0 ? "+" : "") + juce::String (v, 1); };
        s.valid = true;

        // frequencia dominante nos graves/medios (80-400 Hz)
        int dom = 0;
        for (int b = 0; b <= 7; ++b) if (raw[(size_t) b] > raw[(size_t) dom]) dom = b;
        const float domHz = centers()[(size_t) dom];

        // CLEAN: passa-alta e gate
        const float hp = std::round (juce::jlimit (60.f, 110.f, 0.6f * domHz));
        s.values.push_back ({ "clean_hp", hp });
        s.lines.add ("Sua voz tem mais forca perto de " + juce::String ((int) domHz) + " Hz. Passa-alta em " + juce::String ((int) hp) + " Hz: corta rumble sem afinar a voz.");
        if ((int) silentRms.size() >= 10)
        {
            const float nf = percentile (silentRms, 0.5f);          // ruido medido nas pausas
            const float gate = std::round (juce::jlimit (-80.f, -50.f, nf + 8.f));
            s.values.push_back ({ "clean_gate", gate });
            s.values.push_back ({ "clean_reduce", nf > -65.f ? 0.5f : 0.3f });
            s.lines.add ("Ruido de fundo nas pausas: " + juce::String ((int) nf) + " dB. Gate em " + juce::String ((int) gate) + " dB.");
        }
        else
            s.lines.add ("Nao achei pausas (silencio) para medir o ruido de fundo. Gate mantido como esta.");

        // EQ: graves (prateleira), medio (sino no pior desvio), agudos (prateleira)
        const float devLow = (dev[1] + dev[2] + dev[3]) / 3.f;
        const float low = std::round (juce::jlimit (-6.f, 4.f, -0.7f * devLow) * 2.f) / 2.f;
        s.values.push_back ({ "eq_low", low });
        if (std::abs (low) >= 0.5f)
            s.lines.add ("Graves (100-160 Hz) " + sgn (r1 (devLow)) + " dB em relacao ao esperado. EQ Low " + sgn (low) + " dB.");

        std::array<float, NB> sm {};
        for (int b = 0; b < NB; ++b)
        {
            const float a = dev[(size_t) juce::jmax (0, b - 1)], c = dev[(size_t) juce::jmin (NB - 1, b + 1)];
            sm[(size_t) b] = 0.25f * a + 0.5f * dev[(size_t) b] + 0.25f * c;
        }
        int worst = 4;
        for (int b = 4; b <= 18; ++b) if (std::abs (sm[(size_t) b]) > std::abs (sm[(size_t) worst])) worst = b;
        float midG = std::abs (sm[(size_t) worst]) < 1.5f ? 0.f : juce::jlimit (-6.f, 3.f, -0.7f * sm[(size_t) worst]);
        midG = std::round (midG * 2.f) / 2.f;
        s.values.push_back ({ "eq_midf", centers()[(size_t) worst] });
        s.values.push_back ({ "eq_midg", midG });
        s.values.push_back ({ "eq_midq", 1.2f });
        if (midG != 0.f)
            s.lines.add ("Maior desvio em " + juce::String ((int) centers()[(size_t) worst]) + " Hz (" + sgn (r1 (sm[(size_t) worst])) + " dB). EQ Mid: " + sgn (midG) + " dB nessa frequencia.");
        else
            s.lines.add ("Os medios estao equilibrados. EQ Mid sem ganho.");

        const float devHigh = (dev[19] + dev[20] + dev[21] + dev[22]) / 4.f;
        const float high = std::round (juce::jlimit (-4.f, 5.f, -0.6f * devHigh) * 2.f) / 2.f;
        s.values.push_back ({ "eq_high", high });
        if (std::abs (high) >= 0.5f)
            s.lines.add ("Agudos (6-12 kHz) " + sgn (r1 (devHigh)) + " dB. EQ High " + sgn (high) + " dB.");

        // DE-ESS: acha a faixa dos "S"
        int sib = 17;
        for (int b = 17; b <= 21; ++b) if (dev[(size_t) b] > dev[(size_t) sib]) sib = b;
        double bandSum = 0;
        for (int b = sib - 1; b <= sib + 1; ++b) bandSum += sumPow[(size_t) b] / voiced;
        const float bandDb = 10.f * std::log10 ((float) bandSum + 1.0e-12f);
        const float dsThr = std::round (juce::jlimit (-50.f, -5.f, bandDb + 7.f));
        const float sibDiff = 10.f * std::log10 ((float) sibMax + 1.0e-12f) - 10.f * std::log10 ((float) (sibSum / voiced) + 1.0e-12f);
        const float dsAmt = sibDiff > 10.f ? 0.8f : sibDiff > 6.f ? 0.6f : 0.4f;
        s.values.push_back ({ "deess_freq", centers()[(size_t) sib] });
        s.values.push_back ({ "deess_thresh", dsThr });
        s.values.push_back ({ "deess_amount", dsAmt });
        s.lines.add ("Os \"S\" aparecem mais perto de " + juce::String ((int) centers()[(size_t) sib]) + " Hz. De-Ess nessa faixa, limite " + juce::String ((int) dsThr) + " dB.");

        // COMP: limite pela dinamica real da voz
        const float p75 = percentile (voicedRms, 0.75f), p95 = percentile (voicedRms, 0.95f), p10 = percentile (voicedRms, 0.10f);
        const float cThr = std::round (juce::jlimit (-40.f, -8.f, p75 + 2.f));
        const float range = p95 - p10;
        const float ratio = range > 18.f ? 4.5f : range > 12.f ? 3.5f : 2.8f;
        s.values.push_back ({ "comp_thresh", cThr });
        s.values.push_back ({ "comp_ratio", ratio });
        s.lines.add ("Variacao de volume da voz: " + juce::String ((int) range) + " dB. Compressor: limite " + juce::String ((int) cThr) + " dB, ratio " + juce::String (ratio, 1) + ":1.");

        if (clipSamples > 0)
            s.lines.add ("ATENCAO: " + juce::String (clipSamples) + " amostras estouraram (clipping). Baixe o ganho de entrada e grave de novo.");
        if (peakAbs < 0.1f)
            s.lines.add ("Aviso: o nivel de entrada esta baixo (pico " + juce::String ((int) juce::Decibels::gainToDecibels (peakAbs)) + " dBFS). Verifique o ganho de entrada.");
        s.lines.add ("Os valores sao um ponto de partida: confira de ouvido antes de aceitar.");
        return s;
    }

private:
    static float percentile (std::vector<float> v, float q)
    {
        if (v.empty()) return -90.f;
        std::sort (v.begin(), v.end());
        return v[(size_t) (q * (float) (v.size() - 1))];
    }

    void rawDb (std::array<float, NB>& raw) const
    {
        for (int b = 0; b < NB; ++b)
            raw[(size_t) b] = 10.f * std::log10 ((float) (sumPow[(size_t) b] / std::max (1, voiced)) + 1.0e-12f);
    }

    void processFrame (const float* x)
    {
        double e = 0; float pk = 0;
        for (int i = 0; i < fftSize; ++i) { e += (double) x[i] * x[i]; pk = std::max (pk, std::abs (x[i])); if (std::abs (x[i]) >= 0.999f) ++clipSamples; }
        const float rmsDb = 10.f * std::log10 ((float) (e / fftSize) + 1.0e-12f);
        ++total; peakAbs = std::max (peakAbs, pk);
        if (rmsDb < -48.f) { if (silentRms.size() < 6000) silentRms.push_back (rmsDb); return; }   // pausa
        ++voiced;
        if (voicedRms.size() < 6000) voicedRms.push_back (rmsDb);
        for (int i = 0; i < fftSize; ++i) fftData[(size_t) i] = x[i] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        double sib = 0;
        for (int b = 0; b < NB; ++b)
        {
            double p = 0;
            for (int k = lo[(size_t) b]; k < hi[(size_t) b]; ++k) p += (double) fftData[(size_t) k] * fftData[(size_t) k];
            const double ms = 2.0 * p / ((double) fftSize * wsq);
            sumPow[(size_t) b] += ms;
            if (b >= 19) sib += ms;
        }
        sibMax = std::max (sibMax, sib); sibSum += sib;
    }

    juce::dsp::FFT fft;
    juce::AbstractFifo fifo;
    std::vector<float> ring, window, fftData, acc;
    double wsq = 0, sr = 44100.0;
    std::array<int, NB> lo {}, hi {};
    std::atomic<bool> running { false };

    std::array<double, NB> sumPow {};
    int voiced = 0, total = 0, clipSamples = 0;
    float peakAbs = 0.f;
    double sibMax = 0.0, sibSum = 0.0;
    std::vector<float> silentRms, voicedRms;
};
