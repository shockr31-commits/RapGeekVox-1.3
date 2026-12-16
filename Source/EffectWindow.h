#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <complex>
#include <functional>
#include "PluginProcessor.h"
#include "Explain.h"
#include "Theme.h"

// Janela grande de um efeito: imagem que muda com os botoes + knobs + explicacao em linguagem simples.
class EffectWindow : public juce::Component, private juce::Timer
{
public:
    EffectWindow (RGVProcessor& p, int channel, int modIdx, bool explain, std::function<void()> closeFn)
        : proc (p), ch (channel), mi (modIdx), showEx (explain), onClose (std::move (closeFn))
    {
        const auto& mod = RGV::modules()[(size_t) mi];
        accent = juce::Colour (mod.colour);
        power.setComponentID ("power"); power.getProperties().set ("accent", (int) mod.colour);
        addAndMakeVisible (power);
        powerA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, RGV::onId (ch, mod.id), power);
        for (const auto& pp : mod.p)
        {
            auto k = std::make_unique<Knob>();
            k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k->s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
            k->s.setPopupDisplayEnabled (true, true, nullptr);
            k->s.getProperties().set ("accent", (int) mod.colour);
            k->s.setDoubleClickReturnValue (true, (double) pp.def);
            k->l.setText (pp.label, juce::dontSendNotification);
            k->l.setJustificationType (juce::Justification::centred);
            k->l.setFont (juce::Font (juce::FontOptions (12.f)));
            k->l.setColour (juce::Label::textColourId, RGVCol::muted);
            k->l.setInterceptsMouseClicks (false, false);
            addAndMakeVisible (k->s); addAndMakeVisible (k->l);
            k->a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, RGV::pid (ch, mod.id, pp.id), k->s);
            knobs.push_back (std::move (k));
        }
        closeBtn.setButtonText ("FECHAR X");
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        explainBtn.setButtonText ("? EXPLICAR");
        explainBtn.setClickingTogglesState (true);
        explainBtn.setToggleState (showEx, juce::dontSendNotification);
        explainBtn.onClick = [this] { showEx = explainBtn.getToggleState(); resized(); repaint(); };
        addAndMakeVisible (closeBtn); addAndMakeVisible (explainBtn);
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xf2261840), 0, r.getY(), juce::Colour (0xf20a0612), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.f);
        g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawRoundedRectangle (r, 12.f, 1.f);
        g.setColour (accent); g.setFont (juce::Font (juce::FontOptions (22.f * sc(), juce::Font::bold)));
        g.drawText (RGVExplain::info (mi).title, rTitle, juce::Justification::centredLeft);
        g.setColour (RGVCol::muted); g.setFont (juce::Font (juce::FontOptions (10.f * sc(), juce::Font::bold)));
        g.drawText (RGV::chTitle (ch), rTitle.withTrimmedLeft ((int) (360 * sc())), juce::Justification::centredLeft);

        paintVisual (g, rVis.toFloat());

        if (showEx)
        {
            auto ex = rEx.toFloat();
            g.setColour (juce::Colour (0x66000000)); g.fillRoundedRectangle (ex, 10.f);
            g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (ex, 10.f, 1.f);
            juce::AttributedString as;
            as.setWordWrap (juce::AttributedString::byWord);
            for (const auto& s : RGVExplain::info (mi).secs)
            {
                as.append (juce::String (s.head) + "\n", juce::Font (juce::FontOptions (10.5f * sc(), juce::Font::bold)), RGVCol::hot);
                as.append (juce::String (s.body) + "\n\n", juce::Font (juce::FontOptions (12.f * sc())), RGVCol::text);
            }
            juce::TextLayout tl;
            tl.createLayout (as, ex.getWidth() - 28.f * sc());
            tl.draw (g, ex.reduced (14.f * sc()));
        }
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced ((int) (16 * sc()));
        auto top = b.removeFromTop ((int) (36 * sc()));
        rTitle = top;
        closeBtn.setBounds (top.removeFromRight ((int) (110 * sc())).reduced (0, 2));
        top.removeFromRight ((int) (8 * sc()));
        explainBtn.setBounds (top.removeFromRight ((int) (120 * sc())).reduced (0, 2));
        top.removeFromRight ((int) (8 * sc()));
        power.setBounds (top.removeFromRight ((int) (34 * sc())));
        b.removeFromTop ((int) (10 * sc()));
        if (showEx) { rEx = b.removeFromRight ((int) (360 * sc())); b.removeFromRight ((int) (14 * sc())); }
        else rEx = {};
        auto kn = b.removeFromBottom ((int) (120 * sc()));
        b.removeFromBottom ((int) (10 * sc()));
        rVis = b;
        const int n = (int) knobs.size(), cw = juce::jmin ((int) (110 * sc()), kn.getWidth() / juce::jmax (1, n));
        auto row = kn.withSizeKeepingCentre (cw * n, kn.getHeight());
        for (int i = 0; i < n; ++i)
        {
            auto cell = row.removeFromLeft (cw);
            knobs[(size_t) i]->l.setBounds (cell.removeFromBottom ((int) (20 * sc())));
            knobs[(size_t) i]->s.setBounds (cell.reduced ((int) (6 * sc())));
        }
    }

private:
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };

    float sc() const { return juce::jmax (0.5f, (float) getWidth() / 1240.f); }
    void timerCallback() override { repaint (rVis); }

    float v (int k) const
    {
        const auto& m = RGV::modules()[(size_t) mi];
        return proc.apvts.getRawParameterValue (RGV::pid (ch, m.id, m.p[(size_t) k].id))->load();
    }
    static double biMag (const Biquad& b, double f, double sr)
    {
        using C = std::complex<double>;
        const double w = 2.0 * juce::MathConstants<double>::pi * f / sr;
        const C z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        return std::abs ((b.b0 + b.b1 * z1 + b.b2 * z2) / (1.0 + b.a1 * z1 + b.a2 * z2));
    }
    static float specModel (float f)   // forma tipica de uma voz (so para desenhar)
    {
        auto g = [] (float x, float c, float w) { return std::exp (-std::pow (std::log10 (x / c), 2.f) / w); };
        return 0.55f * g (f, 180.f, 0.08f) + 0.35f * g (f, 2500.f, 0.1f) + 0.15f * g (f, 7000.f, 0.15f) + 0.04f;
    }
    float xOf (juce::Rectangle<float> a, float f) const { return a.getX() + a.getWidth() * std::log10 (f / 20.f) / 3.f; }
    void text (juce::Graphics& g, const juce::String& t, float x, float y, float w, juce::Colour c, float size, juce::Justification j = juce::Justification::centredLeft) const
    {
        g.setColour (c); g.setFont (juce::Font (juce::FontOptions (size * sc())));
        g.drawText (t, juce::Rectangle<float> (x, y, w, 16.f * sc()).toNearestInt(), j);
    }

    void paintVisual (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff140b22), r.getX(), r.getY(), juce::Colour (0xff07040d), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.f);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r, 10.f, 1.f);
        auto a = r.reduced (20.f * sc(), 26.f * sc());
        switch (mi)
        {
            case RGV::CLEAN: visClean (g, a); break;
            case RGV::EQ:    visEq (g, a);    break;
            case RGV::COMP:  visComp (g, a);  break;
            case RGV::DEESS: visDeess (g, a); break;
            case RGV::SAT:   visSat (g, a);   break;
            case RGV::DBL:   visDbl (g, a);   break;
            case RGV::DLY:   visDly (g, a);   break;
            case RGV::REV:   visRev (g, a);   break;
            case RGV::LIM:   visLim (g, a);   break;
            default: break;
        }
    }

    // ---- CLEAN: voz tipica com a parte cortada pela passa-alta em rosa
    void visClean (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float hp = v (0), gate = v (1), red = v (2);
        Biquad b1; b1.highpass (48000.0, hp);
        const int n = 90; const float bw = a.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float f = 20.f * std::pow (10.f, 3.f * (float) i / (float) (n - 1));
            const float h = a.getHeight() * 0.85f * specModel (f) / 0.6f * 0.7f;
            const float m = (float) std::pow (biMag (b1, f, 48000.0), 2.0);
            const float kept = h * m, x = a.getX() + (float) i * bw;
            g.setColour (RGVCol::violet); g.fillRect (x, a.getBottom() - kept, bw - 1.f, kept);
            g.setColour (RGVCol::pink.withAlpha (0.55f)); g.fillRect (x, a.getBottom() - h, bw - 1.f, h - kept);
        }
        const float hx = xOf (a, hp);
        g.setColour (RGVCol::pink); g.drawVerticalLine ((int) hx, a.getY(), a.getBottom());
        text (g, "corta aqui: " + juce::String ((int) hp) + " Hz", hx + 6.f, a.getY(), 220.f * sc(), RGVCol::pink, 13.f);
        text (g, "rosa = o que sai · violeta = sua voz que fica", a.getX(), a.getY() + 20.f * sc(), 400.f * sc(), RGVCol::muted, 12.f);
        text (g, "Gate: abaixo de " + juce::String ((int) gate) + " dB o ruído é abafado em " + juce::String ((int) (red * 100)) + "%", a.getX(), a.getBottom() + 4.f * sc(), a.getWidth(), RGVCol::muted, 12.f);
        text (g, "grave", a.getX(), a.getBottom() - 16.f * sc(), 60.f, RGVCol::muted, 11.f);
        text (g, "agudo", a.getRight() - 60.f, a.getBottom() - 16.f * sc(), 60.f, RGVCol::muted, 11.f, juce::Justification::centredRight);
    }

    // ---- EQ: curva calculada com os mesmos filtros do processamento
    void visEq (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float lo = v (0), mf = v (1), mg = v (2), mq = v (3), hi = v (4);
        Biquad bl, bm, bh; const double sr = 48000.0;
        const bool aL = std::abs (lo) > 0.05f, aM = std::abs (mg) > 0.05f, aH = std::abs (hi) > 0.05f;
        if (aL) bl.lowShelf (sr, 120.0, lo); if (aM) bm.peak (sr, mf, mq, mg); if (aH) bh.highShelf (sr, 8000.0, hi);
        auto Y = [&] (float db) { return a.getCentreY() - db / 15.f * a.getHeight() * 0.5f; };
        for (int zi = 0; zi < 3; ++zi)
        {
            const float x0 = xOf (a, zi == 0 ? 20.f : zi == 1 ? 250.f : 4000.f), x1 = xOf (a, zi == 0 ? 250.f : zi == 1 ? 4000.f : 20000.f);
            g.setColour (juce::Colours::white.withAlpha (zi == 1 ? 0.03f : 0.07f)); g.fillRect (x0, a.getY(), x1 - x0, a.getHeight());
            text (g, zi == 0 ? "GRAVE · o corpo" : zi == 1 ? "MÉDIO · a voz" : "AGUDO · o brilho", x0, a.getBottom() - 4.f * sc(), x1 - x0, RGVCol::muted, 12.f, juce::Justification::centred);
        }
        for (float db : { -12.f, -6.f, 0.f, 6.f, 12.f })
        {
            g.setColour (juce::Colours::white.withAlpha (db == 0.f ? 0.3f : 0.08f)); g.drawHorizontalLine ((int) Y (db), a.getX(), a.getRight());
            text (g, (db > 0 ? "+" : "") + juce::String ((int) db), a.getX() - 2.f, Y (db) - 16.f * sc(), 30.f, RGVCol::muted, 10.f);
        }
        juce::Path p, fill; const int n = (int) a.getWidth();
        for (int i = 0; i <= n; i += 2)
        {
            const float f = 20.f * std::pow (10.f, 3.f * (float) i / (float) n);
            double m = 1.0; if (aL) m *= biMag (bl, f, sr); if (aM) m *= biMag (bm, f, sr); if (aH) m *= biMag (bh, f, sr);
            const float y = Y (juce::jlimit (-15.f, 15.f, (float) (20.0 * std::log10 (m))));
            if (i == 0) { p.startNewSubPath (a.getX(), y); fill.startNewSubPath (a.getX(), Y (0)); fill.lineTo (a.getX(), y); }
            else { p.lineTo (a.getX() + (float) i, y); fill.lineTo (a.getX() + (float) i, y); }
        }
        fill.lineTo (a.getRight(), Y (0)); fill.closeSubPath();
        g.setColour (RGVCol::pink.withAlpha (0.16f)); g.fillPath (fill);
        g.setColour (RGVCol::pink); g.strokePath (p, juce::PathStrokeType (3.f));
        auto node = [&] (float f, float gdb, juce::Colour c)
        {
            const float x = xOf (a, f), y = Y (juce::jlimit (-15.f, 15.f, gdb));
            g.setColour (juce::Colour (0xff1a0a20)); g.fillEllipse (x - 8.f, y - 8.f, 16.f, 16.f);
            g.setColour (c); g.drawEllipse (x - 8.f, y - 8.f, 16.f, 16.f, 2.f);
        };
        node (120.f, lo, RGVCol::violet); node (mf, mg, RGVCol::salmon); node (8000.f, hi, RGVCol::violet);
        text (g, "a curva rosa é exatamente o que o plugin faz com a sua voz", a.getX(), a.getY() - 20.f * sc(), a.getWidth(), RGVCol::muted, 12.f);
    }

    // ---- COMP: curva entrada x saida + reducao ao vivo
    void visComp (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float thr = v (0), ratio = juce::jmax (1.f, v (1)), mk = v (4);
        auto side = a.removeFromLeft (juce::jmin (a.getWidth() * 0.62f, a.getHeight()));
        auto X = [&] (float db) { return side.getX() + side.getWidth() * (db + 60.f) / 60.f; };
        auto Y = [&] (float db) { return side.getBottom() - side.getHeight() * juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f); };
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        for (int d = -60; d <= 0; d += 12) { g.drawVerticalLine ((int) X ((float) d), side.getY(), side.getBottom()); g.drawHorizontalLine ((int) Y ((float) d), side.getX(), side.getRight()); }
        juce::Path diag; diag.startNewSubPath (X (-60.f), Y (-60.f)); diag.lineTo (X (0.f), Y (0.f));
        const float dash[] = { 5.f, 5.f }; juce::Path dd; juce::PathStrokeType (1.5f).createDashedStroke (dd, diag, dash, 2);
        g.setColour (RGVCol::muted.withAlpha (0.6f)); g.fillPath (dd);
        const float slope = 1.f / ratio - 1.f, knee = 6.f;
        juce::Path c;
        for (int i = 0; i <= 120; ++i)
        {
            const float in = -60.f + (float) i * 0.5f, over = in - thr;
            float gr = 0.f;
            if (2.f * over < -knee) gr = 0.f;
            else if (2.f * std::abs (over) <= knee) gr = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.f * knee);
            else gr = slope * over;
            const float out = in + gr + mk;
            if (i == 0) c.startNewSubPath (X (in), Y (out)); else c.lineTo (X (in), Y (out));
        }
        g.setColour (RGVCol::violet); g.strokePath (c, juce::PathStrokeType (3.f));
        g.setColour (RGVCol::pink); g.fillEllipse (X (thr) - 5.f, Y (thr + mk) - 5.f, 10.f, 10.f);
        text (g, "entra (dB) →", side.getX(), side.getBottom() + 4.f * sc(), 120.f, RGVCol::muted, 11.f);
        text (g, "sai (dB) ↑", side.getX() + 4.f, side.getY() - 18.f * sc(), 120.f, RGVCol::muted, 11.f);
        text (g, "tracejado = sem compressor · violeta = com compressor", side.getX() + 6.f, side.getY() + 4.f, side.getWidth(), RGVCol::muted, 11.f);
        const float gr = proc.compGr[ch].load();
        auto m = a.withTrimmedLeft (30.f * sc());
        text (g, "Redução agora", m.getX(), m.getY(), m.getWidth(), RGVCol::hot, 12.f);
        text (g, juce::String (gr, 1) + " dB", m.getX(), m.getY() + 22.f * sc(), m.getWidth(), RGVCol::text, 30.f);
        auto bar = juce::Rectangle<float> (m.getX(), m.getY() + 70.f * sc(), 30.f * sc(), m.getHeight() - 80.f * sc());
        g.setColour (juce::Colour (0xff0c0814)); g.fillRoundedRectangle (bar, 4.f);
        const float fillH = bar.getHeight() * juce::jlimit (0.f, 1.f, -gr / 20.f);
        g.setColour (RGVCol::pink); g.fillRoundedRectangle (bar.withHeight (fillH), 4.f);
        text (g, "quanto o volume foi abaixado", bar.getRight() + 8.f, bar.getY(), m.getWidth(), RGVCol::muted, 11.f);
    }

    // ---- DE-ESS: onde esta o chiado e quanto ele e segurado
    void visDeess (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float fc = v (0), thr = v (1), amt = v (2);
        const int n = 90; const float bw = a.getWidth() / (float) n;
        const float f0 = fc / 1.35f, f1 = fc * 1.35f;
        for (int i = 0; i < n; ++i)
        {
            const float f = 20.f * std::pow (10.f, 3.f * (float) i / (float) (n - 1));
            float h = a.getHeight() * 0.9f * specModel (f) / 0.6f * 0.7f;
            const bool inBand = f >= f0 && f <= f1, sib = f > 4000.f;
            if (sib) h *= 1.4f;
            const float x = a.getX() + (float) i * bw;
            if (inBand)
            {
                const float cut = h * (1.f - 0.5f * amt);
                g.setColour (RGVCol::pink.withAlpha (0.3f)); g.fillRect (x, a.getBottom() - h, bw - 1.f, h);
                g.setColour (RGVCol::pink); g.fillRect (x, a.getBottom() - cut, bw - 1.f, cut);
            }
            else { g.setColour (RGVCol::violet); g.fillRect (x, a.getBottom() - h, bw - 1.f, h); }
        }
        const float cx = xOf (a, fc);
        text (g, "aqui mora o chiado do S: " + juce::String (fc / 1000.f, 1) + " kHz", cx - 150.f * sc(), a.getY(), 300.f * sc(), RGVCol::pink, 13.f, juce::Justification::centred);
        text (g, "segura até −" + juce::String (amt * 12.f, 1) + " dB quando o S passa de " + juce::String ((int) thr) + " dB", a.getX(), a.getY() + 22.f * sc(), a.getWidth(), RGVCol::muted, 12.f, juce::Justification::centred);
        text (g, "rosa claro = o S antes · rosa forte = depois", a.getX(), a.getBottom() + 4.f * sc(), a.getWidth(), RGVCol::muted, 11.f);
    }

    // ---- SATURATE: curva de saturacao + onda antes/depois
    void visSat (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float drive = juce::Decibels::decibelsToGain (v (0)), mix = v (2);
        const float norm = 0.5f / std::tanh (0.5f * drive);
        auto f = [&] (float x) { return x * (1.f - mix) + std::tanh (x * drive) * norm * mix; };
        auto left = a.removeFromLeft (juce::jmin (a.getWidth() * 0.45f, a.getHeight())); a.removeFromLeft (30.f * sc());
        auto cx = left.getCentreX(), cy = left.getCentreY(), s = left.getWidth() * 0.5f;
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawHorizontalLine ((int) cy, left.getX(), left.getRight()); g.drawVerticalLine ((int) cx, left.getY(), left.getBottom());
        juce::Path c; for (int i = 0; i <= 100; ++i) { const float x = -1.f + 0.02f * (float) i, y = juce::jlimit (-1.f, 1.f, f (x)); const float px = cx + x * s, py = cy - y * s; if (i == 0) c.startNewSubPath (px, py); else c.lineTo (px, py); }
        g.setColour (RGVCol::pink); g.strokePath (c, juce::PathStrokeType (3.f));
        text (g, "quanto mais curva, mais “quente”", left.getX(), left.getBottom() + 4.f * sc(), left.getWidth(), RGVCol::muted, 11.f);
        auto wv = a; const float wy = wv.getCentreY(), amp = wv.getHeight() * 0.42f;
        juce::Path o, p;
        for (int i = 0; i <= (int) wv.getWidth(); i += 2)
        {
            const float ph = 2.f * juce::MathConstants<float>::pi * 2.f * (float) i / wv.getWidth(), x = std::sin (ph) * 0.8f;
            const float px = wv.getX() + (float) i; if (i == 0) { o.startNewSubPath (px, wy - x * amp); p.startNewSubPath (px, wy - juce::jlimit (-1.f, 1.f, f (x)) * amp / 0.8f * 0.8f); }
            else { o.lineTo (px, wy - x * amp); p.lineTo (px, wy - juce::jlimit (-1.f, 1.f, f (x)) * amp); }
        }
        const float d[] = { 5.f, 5.f }; juce::Path od; juce::PathStrokeType (1.5f).createDashedStroke (od, o, d, 2);
        g.setColour (RGVCol::muted.withAlpha (0.7f)); g.fillPath (od);
        g.setColour (RGVCol::pink); g.strokePath (p, juce::PathStrokeType (3.f));
        text (g, "tracejado: sua voz · rosa: voz saturada", wv.getX(), wv.getBottom() + 4.f * sc(), wv.getWidth(), RGVCol::muted, 11.f);
    }

    // ---- DOUBLER: duas vozes + posicao no estereo
    void visDbl (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float det = v (0), width = v (1), mix = v (2);
        auto top = a.removeFromTop (a.getHeight() * 0.7f); a.removeFromTop (14.f * sc());
        auto wave = [&] (float cy, float amp, float ph, juce::Colour c, float th)
        {
            juce::Path p; for (int i = 0; i <= (int) top.getWidth(); i += 2) { const float y = cy - amp * std::sin (2.f * juce::MathConstants<float>::pi * 3.f * (float) i / top.getWidth() + ph); if (i == 0) p.startNewSubPath (top.getX(), y); else p.lineTo (top.getX() + (float) i, y); }
            g.setColour (c); g.strokePath (p, juce::PathStrokeType (th));
        };
        const float h = top.getHeight() / 3.f, ph2 = det / 40.f * juce::MathConstants<float>::pi * 0.8f;
        wave (top.getY() + h * 0.5f, h * 0.35f, 0.f, RGVCol::violet, 2.5f);
        wave (top.getY() + h * 1.5f, h * 0.35f * (0.4f + 0.6f * mix), ph2, RGVCol::pink, 2.5f);
        wave (top.getY() + h * 2.5f, h * 0.42f, 0.f, juce::Colours::white, 3.5f);
        text (g, "sua voz", top.getX(), top.getY(), 200.f, RGVCol::violet, 12.f);
        text (g, "cópia (desafinada " + juce::String (det, 0) + " centésimos)", top.getX(), top.getY() + h, 400.f, RGVCol::pink, 12.f);
        text (g, "resultado: voz grossa e larga", top.getX(), top.getY() + 2.f * h, 300.f, juce::Colours::white, 12.f);
        const float cx = a.getCentreX(), cy = a.getCentreY(), half = a.getWidth() * 0.45f;
        g.setColour (RGVCol::muted.withAlpha (0.5f)); g.drawHorizontalLine ((int) cy, cx - half, cx + half);
        g.setColour (RGVCol::violet); g.fillEllipse (cx - width * half - 8.f, cy - 8.f, 16.f, 16.f);
        g.setColour (RGVCol::pink);   g.fillEllipse (cx + width * half - 8.f, cy - 8.f, 16.f, 16.f);
        text (g, "fone E", cx - half - 10.f, cy + 10.f, 80.f, RGVCol::muted, 11.f); text (g, "fone D", cx + half - 60.f, cy + 10.f, 80.f, RGVCol::muted, 11.f, juce::Justification::centredRight);
        text (g, "Width: o quão longe as vozes ficam uma da outra", a.getX(), a.getBottom() - 6.f, a.getWidth(), RGVCol::muted, 11.f, juce::Justification::centred);
    }

    // ---- DELAY: ecos no tempo
    void visDly (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float time = v (0), fb = v (1), mix = v (2);
        const int taps = 7; const double now = juce::Time::getMillisecondCounterHiRes();
        const float span = time * (float) taps * 1.05f, base = a.getBottom() - 30.f * sc(), maxH = a.getHeight() - 60.f * sc();
        auto X = [&] (float ms) { return a.getX() + a.getWidth() * ms / span; };
        g.setColour (RGVCol::muted.withAlpha (0.5f)); g.drawHorizontalLine ((int) base, a.getX(), a.getRight());
        for (int k = 0; k <= taps; ++k)
        {
            const float amp = k == 0 ? 1.f : mix * std::pow (fb, (float) (k - 1));
            if (amp < 0.02f) continue;
            const float h = maxH * amp, x = X (time * (float) k);
            const float pulse = 0.55f + 0.45f * (float) std::sin (now / 350.0 - k * 0.9);
            g.setColour ((k == 0 ? juce::Colours::white : RGVCol::pink).withAlpha (k == 0 ? 1.f : pulse));
            g.fillRoundedRectangle (x - 9.f, base - h, 18.f, h, 3.f);
            text (g, k == 0 ? "voz" : "eco " + juce::String (k), x - 30.f, base + 4.f, 60.f, RGVCol::muted, 11.f, juce::Justification::centred);
            if (k > 0) text (g, juce::String ((int) (time * (float) k)) + " ms", x - 30.f, base - h - 18.f * sc(), 60.f, RGVCol::muted, 10.f, juce::Justification::centred);
        }
        text (g, "cada eco volta " + juce::String ((int) (fb * 100)) + "% do anterior, no volume " + juce::String ((int) (mix * 100)) + "%", a.getX(), a.getY() - 20.f * sc(), a.getWidth(), RGVCol::muted, 12.f);
    }

    // ---- REVERB: a sala (estilo do FL) que cresce com o Size
    void visRev (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float size = v (0), damp = v (1), mix = v (2);
        const float cx = a.getCentreX(), rx = juce::jmap (size, 0.f, 1.f, 0.22f, 0.5f) * a.getWidth() * 0.9f;
        const float ry = rx * 0.2f, hgt = juce::jmap (size, 0.f, 1.f, 0.35f, 0.72f) * a.getHeight();
        const float yt = a.getCentreY() - hgt * 0.5f, yb = yt + hgt;
        const auto col = RGVCol::salmon.interpolatedWith (juce::Colour (0xff6a4a7a), damp * 0.8f);
        const int n = 36;
        for (int k = 0; k < n; ++k)
        {
            const float th = juce::MathConstants<float>::twoPi * (float) k / (float) n, x = cx + rx * std::cos (th);
            g.setColour (col.withAlpha (std::sin (th) >= 0 ? 0.85f : 0.28f));
            g.drawLine (x, yt + ry * std::sin (th), x, yb + ry * std::sin (th), 1.f);
        }
        for (float f : { 0.f, 0.25f, 0.5f, 0.75f, 1.f }) { g.setColour (col.withAlpha (f == 0.f || f == 1.f ? 0.95f : 0.4f)); g.drawEllipse (cx - rx, yt + hgt * f - ry, rx * 2.f, ry * 2.f, 1.4f); }
        const double t = juce::Time::getMillisecondCounterHiRes() / 3200.0;
        const float srcY = yb - hgt * 0.15f;
        for (int k = 0; k < 3; ++k)
        {
            const float p = (float) std::fmod (t + k / 3.0, 1.0);
            g.setColour (juce::Colours::white.withAlpha ((1.f - p) * (0.2f + 0.7f * mix)));
            g.drawEllipse (cx - rx * p, srcY - ry * p, rx * 2.f * p, ry * 2.f * p, 1.6f);
        }
        g.setColour (juce::Colours::white); g.fillEllipse (cx - 5.f, srcY - 5.f, 10.f, 10.f);
        text (g, "sua voz", cx + 10.f, srcY - 8.f, 80.f, juce::Colours::white, 12.f);
        const char* nm = size < 0.2f ? "BANHEIRO" : size < 0.45f ? "SALA" : size < 0.7f ? "SALA GRANDE" : size < 0.9f ? "IGREJA" : "ESTÁDIO";
        text (g, juce::String ("tamanho da sala: ") + nm, a.getX(), a.getY() - 20.f * sc(), a.getWidth(), RGVCol::hot, 14.f, juce::Justification::centred);
        text (g, "as ondas são o som batendo nas paredes e voltando", a.getX(), a.getBottom() + 2.f * sc(), a.getWidth(), RGVCol::muted, 11.f, juce::Justification::centred);
    }

    // ---- LIMITER: teto de volume
    void visLim (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const float ceil = juce::Decibels::decibelsToGain (v (0)), gain = juce::Decibels::decibelsToGain (v (1));
        static const float h0[] = { .3f, .64f, .4f, .9f, .5f, 1.f, .36f, .8f, .58f, .96f, .44f, .7f, .34f, .88f, .52f, 1.f, .4f, .76f, .6f, .94f, .3f, .84f, .5f, .7f };
        const int n = (int) (sizeof (h0) / sizeof (h0[0])); const float bw = a.getWidth() / (float) n, half = a.getHeight() * 0.5f * 0.92f, cy = a.getCentreY();
        for (int i = 0; i < n; ++i)
        {
            const float h = juce::jmin (1.f, h0[i] * gain * 0.55f), c = juce::jmin (h, ceil), x = a.getX() + (float) i * bw;
            if (h > c) { g.setColour (RGVCol::pink.withAlpha (0.3f)); g.fillRect (x + 2.f, cy - h * half, bw - 4.f, h * 2.f * half); }
            g.setColour (RGVCol::violet); g.fillRect (x + 2.f, cy - c * half, bw - 4.f, c * 2.f * half);
        }
        for (int s = -1; s <= 1; s += 2) { g.setColour (RGVCol::pink); g.drawHorizontalLine ((int) (cy - (float) s * ceil * half), a.getX(), a.getRight()); }
        text (g, "teto: " + juce::String (v (0), 1) + " dB — daqui o volume não passa", a.getX(), cy - ceil * half - 20.f * sc(), a.getWidth(), RGVCol::pink, 13.f);
        text (g, "rosa claro = o que seria cortado · violeta = o que passa", a.getX(), a.getBottom() + 2.f * sc(), a.getWidth(), RGVCol::muted, 11.f);
    }

    RGVProcessor& proc;
    int ch, mi; bool showEx;
    std::function<void()> onClose;
    juce::Colour accent;
    juce::ToggleButton power; juce::TextButton closeBtn, explainBtn;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerA;
    juce::Rectangle<int> rTitle, rVis, rEx;
};
