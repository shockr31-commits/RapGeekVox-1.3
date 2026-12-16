#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>
#include <atomic>
#include "Params.h"

// Valores dos parametros de um canal, lidos uma vez por bloco.
struct Snap
{
    float p[RGV::NumMod][8] {};
    bool  on[RGV::NumMod] {};
};

// Filtro biquad estereo (sem alocacao de memoria, seguro para a thread de audio).
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] { 0, 0 }, z2[2] { 0, 0 };

    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }

    inline float tick (int c, float xf)
    {
        const double x = xf;
        const double y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return (float) y;
    }

    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }

    static double fix (double sr, double f) { return juce::jlimit (10.0, sr * 0.45, f); }

    void highpass (double sr, double f, double q = 0.7071)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * fix (sr, f) / sr, cs = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    void lowpass (double sr, double f, double q = 0.7071)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * fix (sr, f) / sr, cs = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    void bandpass (double sr, double f, double q)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * fix (sr, f) / sr, cs = std::cos (w), al = std::sin (w) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * cs, 1 - al);
    }
    void peak (double sr, double f, double q, double gDb)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * fix (sr, f) / sr;
        const double cs = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
    }
    void lowShelf (double sr, double f, double gDb)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * fix (sr, f) / sr;
        const double cs = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), be = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * cs + be), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - be),
             (A + 1) + (A - 1) * cs + be, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - be);
    }
    void highShelf (double sr, double f, double gDb)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * fix (sr, f) / sr;
        const double cs = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), be = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * cs + be), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - be),
             (A + 1) - (A - 1) * cs + be, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - be);
    }
};

// Cadeia completa de um canal: Clean > EQ > Comp > De-Ess > Saturate > Doubler > Delay > Reverb > Limiter
class Chain
{
public:
    std::atomic<float> grDb { 0.0f };   // reducao do compressor (para o medidor)

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (auto* b : { &hp1, &hp2, &eqLo, &eqMid, &eqHi, &dsHp, &dsBp, &satLp, &dlyLp }) b->reset();
        gateEnv = 0; gateGain = 1; compGr = 0; dsEnv = 0; dsGain = 1;
        dblBuf.assign ((size_t) (sr * 0.08) + 8, 0.f); dblPos = 0; dblPh1 = 0; dblPh2 = 0.37;
        dlySize = (int) (sr * 1.2) + 8;
        for (auto& d : dlyBuf) d.assign ((size_t) dlySize, 0.f);
        dlyPos = 0; dlyTime = (float) (sr * 0.28);
        reverb.setSampleRate (sr); reverb.reset();
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sr; spec.maximumBlockSize = (juce::uint32) juce::jmax (16, maxBlock); spec.numChannels = 2;
        limiter.prepare (spec); limiter.reset();
    }

    void process (float* L, float* R, int n, const Snap& s)
    {
        using namespace RGV;
        float grWorst = 0.f;

        // ---- CLEAN: passa-alta (24 dB/oitava) + gate suave
        if (s.on[CLEAN])
        {
            const float* c = s.p[CLEAN];
            hp1.highpass (sr, c[0]); hp2.highpass (sr, c[0]);
            const float thr = c[1], maxRed = c[2] * 30.f;
            const float aA = coef (0.001f), aR = coef (0.06f), gC = coef (0.03f), gO = coef (0.003f);
            for (int i = 0; i < n; ++i)
            {
                L[i] = hp2.tick (0, hp1.tick (0, L[i]));
                R[i] = hp2.tick (1, hp1.tick (1, R[i]));
                const float lvl = std::max (std::abs (L[i]), std::abs (R[i]));
                const float cf = lvl > gateEnv ? aA : aR;
                gateEnv = cf * gateEnv + (1.f - cf) * lvl;
                const float db = 20.f * std::log10 (gateEnv + 1.0e-9f);
                const float red = db < thr ? std::min (maxRed, thr - db) : 0.f;
                const float target = juce::Decibels::decibelsToGain (-red);
                const float cg = target < gateGain ? gC : gO;
                gateGain = cg * gateGain + (1.f - cg) * target;
                L[i] *= gateGain; R[i] *= gateGain;
            }
        }

        // ---- EQ: grave (prateleira 120 Hz), medio (sino), agudo (prateleira 8 kHz)
        if (s.on[EQ])
        {
            const float* c = s.p[EQ];
            const bool aLo = std::abs (c[0]) > 0.05f, aMid = std::abs (c[2]) > 0.05f, aHi = std::abs (c[4]) > 0.05f;
            if (aLo)  eqLo.lowShelf (sr, 120.0, c[0]);
            if (aMid) eqMid.peak (sr, c[1], c[3], c[2]);
            if (aHi)  eqHi.highShelf (sr, 8000.0, c[4]);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* d = ch ? R : L;
                for (int i = 0; i < n; ++i)
                {
                    float x = d[i];
                    if (aLo)  x = eqLo.tick (ch, x);
                    if (aMid) x = eqMid.tick (ch, x);
                    if (aHi)  x = eqHi.tick (ch, x);
                    d[i] = x;
                }
            }
        }

        // ---- COMP: compressor com joelho suave, detector ligado entre os dois lados
        if (s.on[COMP])
        {
            const float* c = s.p[COMP];
            const float thr = c[0], ratio = std::max (1.f, c[1]), knee = 6.f;
            const float ac = coef (c[2] * 0.001f), rc = coef (c[3] * 0.001f);
            const float slope = 1.f / ratio - 1.f;
            for (int i = 0; i < n; ++i)
            {
                const float lvl = std::max (std::abs (L[i]), std::abs (R[i]));
                const float db = 20.f * std::log10 (std::max (lvl, 1.0e-6f));
                const float over = db - thr;
                float target;
                if (2.f * over < -knee)              target = 0.f;
                else if (2.f * std::abs (over) <= knee) target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.f * knee);
                else                                  target = slope * over;
                const float cf = target < compGr ? ac : rc;
                compGr = cf * compGr + (1.f - cf) * target;
                const float g = juce::Decibels::decibelsToGain (compGr + c[4]);
                L[i] *= g; R[i] *= g;
                grWorst = std::min (grWorst, compGr);
            }
        }
        grDb.store (grWorst);

        // ---- DE-ESS: filtro "sino" dinamico: abaixa so a faixa dos "S" quando ela passa do limite
        if (s.on[DEESS])
        {
            const float* c = s.p[DEESS];
            dsBp.bandpass (sr, c[0], 1.0);
            const float thr = c[1], maxRed = c[2] * 12.f;
            const float aA = coef (0.001f), aR = coef (0.04f);
            for (int i = 0; i < n; ++i)
            {
                const float bl = dsBp.tick (0, L[i]), br = dsBp.tick (1, R[i]);   // so a faixa do chiado
                const float sc = std::max (std::abs (bl), std::abs (br));
                const float cf = sc > dsEnv ? aA : aR;
                dsEnv = cf * dsEnv + (1.f - cf) * sc;
                const float db = 20.f * std::log10 (dsEnv + 1.0e-9f);
                const float red = juce::jlimit (0.f, maxRed, db - thr);
                dsGain = 0.7f * dsGain + 0.3f * juce::Decibels::decibelsToGain (-red);
                L[i] -= (1.f - dsGain) * bl;                                       // no centro da faixa o ganho vira dsGain
                R[i] -= (1.f - dsGain) * br;
            }
        }

        // ---- SATURATE: tanh com tom (passa-baixa so no sinal saturado) e mix
        if (s.on[SAT])
        {
            const float* c = s.p[SAT];
            const float g = juce::Decibels::decibelsToGain (c[0]);
            const float norm = 0.5f / std::tanh (0.5f * g), mix = c[2];
            satLp.lowpass (sr, c[1]);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* d = ch ? R : L;
                for (int i = 0; i < n; ++i)
                {
                    const float w = satLp.tick (ch, std::tanh (d[i] * g) * norm);
                    d[i] = d[i] * (1.f - mix) + w * mix;
                }
            }
        }

        // ---- DOUBLER: duas vozes com leve variacao de afinacao, abertas no estereo
        if (s.on[DBL])
        {
            const float* c = s.p[DBL];
            const float width = c[1], mix = c[2];
            const double r1 = 0.4, r2 = 0.55;
            const double ratio = std::pow (2.0, c[0] / 1200.0) - 1.0;
            const double dep1 = ratio / (2.0 * juce::MathConstants<double>::pi * r1) * sr;
            const double dep2 = ratio / (2.0 * juce::MathConstants<double>::pi * r2) * sr;
            const double base1 = 0.018 * sr, base2 = 0.026 * sr, twoPi = 2.0 * juce::MathConstants<double>::pi;
            const int size = (int) dblBuf.size();
            for (int i = 0; i < n; ++i)
            {
                dblBuf[(size_t) dblPos] = 0.5f * (L[i] + R[i]);
                const double d1 = base1 + dep1 * std::sin (twoPi * dblPh1);
                const double d2 = base2 + dep2 * std::sin (twoPi * dblPh2 + juce::MathConstants<double>::pi);
                const float v1 = readFrac (dblBuf, size, dblPos, (float) d1), v2 = readFrac (dblBuf, size, dblPos, (float) d2);
                const float wl = v1 * (0.5f + 0.5f * width) + v2 * (0.5f - 0.5f * width);
                const float wr = v2 * (0.5f + 0.5f * width) + v1 * (0.5f - 0.5f * width);
                L[i] += wl * mix; R[i] += wr * mix;
                dblPos = (dblPos + 1) % size;
                dblPh1 += r1 / sr; if (dblPh1 >= 1.0) dblPh1 -= 1.0;
                dblPh2 += r2 / sr; if (dblPh2 >= 1.0) dblPh2 -= 1.0;
            }
        }

        // ---- DELAY: eco com filtro nas repeticoes
        if (s.on[DLY])
        {
            const float* c = s.p[DLY];
            const float target = (float) (c[0] * 0.001 * sr), fb = c[1], mix = c[2];
            dlyLp.lowpass (sr, 5000.0);
            for (int i = 0; i < n; ++i)
            {
                dlyTime += (target - dlyTime) * 0.0005f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    float* d = ch ? R : L;
                    const float out = readFrac (dlyBuf[ch], dlySize, dlyPos, dlyTime);
                    dlyBuf[ch][(size_t) dlyPos] = d[i] + dlyLp.tick (ch, out) * fb;
                    d[i] += out * mix;
                }
                dlyPos = (dlyPos + 1) % dlySize;
            }
        }

        // ---- REVERB
        if (s.on[REV])
        {
            const float* c = s.p[REV];
            juce::Reverb::Parameters rp;
            rp.roomSize = c[0]; rp.damping = c[1]; rp.wetLevel = c[2] * 0.7f;
            rp.dryLevel = 1.f - c[2] * 0.25f; rp.width = 1.f; rp.freezeMode = 0.f;
            reverb.setParameters (rp);
            reverb.processStereo (L, R, n);
        }

        // ---- LIMITER
        if (s.on[LIM])
        {
            const float* c = s.p[LIM];
            const float g = juce::Decibels::decibelsToGain (c[1]);
            for (int i = 0; i < n; ++i) { L[i] *= g; R[i] *= g; }
            limiter.setThreshold (c[0]); limiter.setRelease (c[2]);
            float* chans[2] = { L, R };
            juce::dsp::AudioBlock<float> blk (chans, 2, (size_t) n);
            juce::dsp::ProcessContextReplacing<float> ctx (blk);
            limiter.process (ctx);
            const float ceil = juce::Decibels::decibelsToGain (c[0]);   // corte de seguranca: nunca passa do teto
            for (int i = 0; i < n; ++i) { L[i] = juce::jlimit (-ceil, ceil, L[i]); R[i] = juce::jlimit (-ceil, ceil, R[i]); }
        }
    }

private:
    float coef (float seconds) const { return std::exp (-1.0f / ((float) sr * seconds)); }

    static float readFrac (const std::vector<float>& b, int size, int pos, float delay)
    {
        float rp = (float) pos - delay;
        while (rp < 0.f) rp += (float) size;
        const int i0 = (int) rp % size, i1 = (i0 + 1) % size;
        const float fr = rp - std::floor (rp);
        return b[(size_t) i0] * (1.f - fr) + b[(size_t) i1] * fr;
    }

    double sr = 44100.0;
    Biquad hp1, hp2, eqLo, eqMid, eqHi, dsHp, dsBp, satLp, dlyLp;
    float gateEnv = 0, gateGain = 1, compGr = 0, dsEnv = 0, dsGain = 1;
    std::vector<float> dblBuf;
    int dblPos = 0;
    double dblPh1 = 0, dblPh2 = 0.37;
    std::vector<float> dlyBuf[2];
    int dlySize = 1, dlyPos = 0;
    float dlyTime = 0;
    juce::Reverb reverb;
    juce::dsp::Limiter<float> limiter;
};
