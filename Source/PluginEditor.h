#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Presets.h"
#include "Theme.h"
#include "EffectWindow.h"

// ---------------------------------------------------------------- visual dos controles
class RGVLook : public juce::LookAndFeel_V4
{
public:
    RGVLook()
    {
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xfff3ecff));
        setColour (juce::TooltipWindow::textColourId, juce::Colour (0xff1a0a20));
        setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xfff3ecff));
        setColour (juce::BubbleComponent::outlineColourId, juce::Colour (0xffff4d94));
    }

    static juce::Colour accentOf (juce::Component& c, juce::Colour def)
    {
        auto v = c.getProperties()["accent"];
        return v.isVoid() ? def : juce::Colour ((juce::uint32) (int) v);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float startA, float endA, juce::Slider& s) override
    {
        const auto acc = accentOf (s, RGVCol::pink);
        const float cx = x + w * 0.5f, cy = y + h * 0.5f, r = juce::jmin (w, h) * 0.5f - 4.f;
        const float angle = startA + pos * (endA - startA);

        juce::Path track; track.addCentredArc (cx, cy, r, r, 0.f, startA, endA, true);
        g.setColour (juce::Colour (0xff120b1c)); g.strokePath (track, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path val; val.addCentredArc (cx, cy, r, r, 0.f, startA, angle, true);
        g.setColour (acc.withAlpha (0.35f)); g.strokePath (val, juce::PathStrokeType (6.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (acc); g.strokePath (val, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r - 6.f;
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (cx - br, cy - br + 3.f, br * 2.f, br * 2.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a5f80), cx - br * 0.3f, cy - br * 0.5f,
                                                 juce::Colour (0xff0c0814), cx + br * 0.6f, cy + br * 0.8f, true));
        g.fillEllipse (cx - br, cy - br, br * 2.f, br * 2.f);
        g.setColour (juce::Colours::white.withAlpha (0.22f)); g.drawEllipse (cx - br, cy - br, br * 2.f, br * 2.f, 1.f);

        juce::Path p; p.addRoundedRectangle (-1.5f, -br + 2.f, 3.f, br * 0.5f, 1.5f);
        p.applyTransform (juce::AffineTransform::rotation (angle).translated (cx, cy));
        g.setColour (acc); g.fillPath (p);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cx = x + w * 0.5f;
        g.setColour (juce::Colour (0xff0c0814)); g.fillRoundedRectangle (cx - 2.f, (float) y, 4.f, (float) h, 2.f);
        juce::Rectangle<float> hd (cx - 10.f, pos - 6.f, 20.f, 12.f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (hd.translated (0, 2.f), 3.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9e0ff), 0, hd.getY(), juce::Colour (0xff8e82a8), 0, hd.getBottom(), false));
        g.fillRoundedRectangle (hd, 3.f);
        g.setColour (RGVCol::pink); g.fillRect (hd.getX() + 3.f, hd.getCentreY() - 0.75f, hd.getWidth() - 6.f, 1.5f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();
        if (b.getComponentID() == "power")
        {
            const auto acc = accentOf (b, RGVCol::pink);
            const auto c = r.getCentre(); const float d = 9.f;
            if (on) { g.setColour (acc.withAlpha (0.3f)); g.fillEllipse (c.x - d, c.y - d, d * 2.f, d * 2.f); }
            g.setColour (on ? acc : juce::Colour (0xff2a2038)); g.fillEllipse (c.x - 4.5f, c.y - 4.5f, 9.f, 9.f);
            g.setColour (acc.withAlpha (hover ? 1.f : 0.7f)); g.drawEllipse (c.x - 4.5f, c.y - 4.5f, 9.f, 9.f, 1.2f);
        }
        else if (b.getComponentID() == "help" || b.getComponentID() == "win")
        {
            const auto acc = accentOf (b, RGVCol::pink); const auto c = r.getCentre();
            g.setColour (acc.withAlpha (hover ? 1.f : 0.8f));
            if (b.getComponentID() == "help")
            {
                g.drawEllipse (c.x - 8.f, c.y - 8.f, 16.f, 16.f, 1.5f);
                g.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
                g.drawText ("?", juce::Rectangle<float> (c.x - 8.f, c.y - 8.f, 16.f, 16.f).toNearestInt(), juce::Justification::centred);
            }
            else
            {
                g.drawRoundedRectangle (c.x - 7.f, c.y - 7.f, 14.f, 14.f, 3.f, 1.5f);
                g.drawLine (c.x - 1.f, c.y + 1.f, c.x + 4.f, c.y - 4.f, 1.5f);
                g.drawLine (c.x + 0.f, c.y - 4.f, c.x + 4.f, c.y - 4.f, 1.5f); g.drawLine (c.x + 4.f, c.y - 4.f, c.x + 4.f, c.y + 0.f, 1.5f);
            }
        }
        else if (b.getComponentID() == "lock")
        {
            const auto c = r.getCentre();
            g.setColour (on ? RGVCol::pink : RGVCol::muted.withAlpha (hover ? 0.9f : 0.55f));
            g.fillRoundedRectangle (c.x - 5.f, c.y - 1.f, 10.f, 8.f, 1.5f);
            g.drawRoundedRectangle (c.x - 3.f, c.y - (on ? 6.f : 8.f), 6.f, 7.f, 2.5f, 1.4f);
        }
        else
        {
            r = r.reduced (1.f);
            g.setColour (on ? RGVCol::pink : juce::Colour (0xcc140c22)); g.fillRoundedRectangle (r, 4.f);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (r, 4.f, 1.f);
            g.setColour (on ? juce::Colour (0xff1a0a20) : RGVCol::text);
            g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
            g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.f);
        const bool on = b.getToggleState();
        if (on) g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff6aa6), 0, r.getY(), juce::Colour (0xffe0337a), 0, r.getBottom(), false));
        else    g.setGradientFill (juce::ColourGradient (juce::Colour (hover ? 0xcc4a3270 : 0xcc3c285a), 0, r.getY(), juce::Colour (0xe6140c22), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.f);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.5f : 0.18f)); g.drawRoundedRectangle (r, 8.f, 1.f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
        g.setColour (b.getToggleState() ? juce::Colour (0xff1a0a20) : RGVCol::text);
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};

// ---------------------------------------------------------------- medidor
struct MeterBar : public juce::Component, private juce::Timer
{
    explicit MeterBar (std::atomic<float>& s) : src (s) { startTimerHz (30); }
    void timerCallback() override { const float v = src.load(); if (std::abs (v - shown) > 0.002f) { shown = v; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0c0814)); g.fillRoundedRectangle (r, 2.f);
        const float db = juce::Decibels::gainToDecibels (shown, -60.f);
        const float norm = juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f);
        const int segs = 32; const float sh = r.getHeight() / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            if ((float) i / (float) segs >= norm) break;
            g.setColour (i > segs * 0.85 ? RGVCol::pink : RGVCol::violet);
            g.fillRect (r.getX(), r.getBottom() - (float) (i + 1) * sh + 1.f, r.getWidth(), sh - 2.f);
        }
    }
    std::atomic<float>& src; float shown = 0.f;
};

// ---------------------------------------------------------------- cartao de um modulo
class ModuleCard : public juce::Component
{
public:
    ModuleCard (juce::AudioProcessorValueTreeState& apvts, int ch, int modIdx, std::function<void(int, bool)> openFn)
    {
        helpBtn.setComponentID ("help"); winBtn.setComponentID ("win");
        helpBtn.getProperties().set ("accent", (int) RGV::modules()[(size_t) modIdx].colour); winBtn.getProperties().set ("accent", (int) RGV::modules()[(size_t) modIdx].colour);
        helpBtn.setTooltip ("O que é isso? Explicação simples"); winBtn.setTooltip ("Abrir a janela grande deste efeito");
        helpBtn.onClick = [openFn, modIdx] { openFn (modIdx, true); };
        winBtn.onClick  = [openFn, modIdx] { openFn (modIdx, false); };
        addAndMakeVisible (helpBtn); addAndMakeVisible (winBtn);
        const auto& mod = RGV::modules()[(size_t) modIdx];
        accent = juce::Colour (mod.colour); title = mod.title;
        power.setComponentID ("power");
        power.getProperties().set ("accent", (int) mod.colour);
        addAndMakeVisible (power);
        lockBtn.setComponentID ("lock");
        lockBtn.setTooltip ("Travar: o RANDOM e os presets nao mexem neste modulo");
        addAndMakeVisible (lockBtn);
        lockA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, RGV::lockId (ch, mod.id), lockBtn);
        powerA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, RGV::onId (ch, mod.id), power);
        for (const auto& p : mod.p)
        {
            auto k = std::make_unique<Knob>();
            k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k->s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
            k->s.setPopupDisplayEnabled (true, true, nullptr);
            k->s.getProperties().set ("accent", (int) mod.colour);
            k->s.setDoubleClickReturnValue (true, (double) p.def);
            k->l.setText (p.label, juce::dontSendNotification);
            k->l.setJustificationType (juce::Justification::centred);
            k->l.setFont (juce::Font (juce::FontOptions (11.f)));
            k->l.setColour (juce::Label::textColourId, RGVCol::muted);
            k->l.setInterceptsMouseClicks (false, false);
            addAndMakeVisible (k->s); addAndMakeVisible (k->l);
            k->a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, RGV::pid (ch, mod.id, p.id), k->s);
            knobs.push_back (std::move (k));
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xc7261840), 0, r.getY(), juce::Colour (0xe60e0818), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.f);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r, 10.f, 1.f);
        g.setColour (accent); g.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
        g.drawText (title, 14, 8, getWidth() - 120, 22, juce::Justification::centredLeft);
    }

    void resized() override
    {
        power.setBounds (getWidth() - 34, 8, 24, 22);
        lockBtn.setBounds (getWidth() - 58, 8, 24, 22);
        winBtn.setBounds (getWidth() - 82, 8, 24, 22);
        helpBtn.setBounds (getWidth() - 106, 8, 24, 22);
        auto area = getLocalBounds().withTrimmedTop (34).reduced (8, 4);
        const int n = (int) knobs.size(), cols = n > 3 ? 3 : n, rows = n > 3 ? 2 : 1;
        const int cw = area.getWidth() / cols, rh = area.getHeight() / rows;
        for (int i = 0; i < n; ++i)
        {
            const int cx = i % cols, cy = i / cols;
            // linhas incompletas ficam centralizadas
            const int inRow = (cy == rows - 1 && n % cols != 0 && rows > 1) ? n % cols : cols;
            const int off = (cols - inRow) * cw / 2;
            juce::Rectangle<int> cell (area.getX() + off + cx * cw, area.getY() + cy * rh, cw, rh);
            knobs[(size_t) i]->l.setBounds (cell.removeFromBottom (16));
            knobs[(size_t) i]->s.setBounds (cell.reduced (2));
        }
    }

private:
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    juce::Colour accent; juce::String title;
    juce::ToggleButton power, lockBtn, helpBtn, winBtn;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerA, lockA;
};

// ---------------------------------------------------------------- editor
class RGVEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RGVEditor (RGVProcessor&);
    ~RGVEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Strip
    {
        juce::TextButton name; juce::Slider fader, pan; juce::ToggleButton mute { "M" }, solo { "S" };
        std::unique_ptr<MeterBar> meter;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fA, pA;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mA, sA;
    };

    void timerCallback() override;
    void selectChannel (int ch);
    void buildBackground();
    void rebuildPresetButtons();
    void refreshPresetToggles();
    void resetHistory (int activePreset);
    void loadPreset (int idx);
    void doRandom();
    void stepHistory (int d);
    void updateCount();
    void showSaveDialog();
    void showSavedMenu();
    void analyzeClicked();
    void applySuggestion();
    void undoSuggestion();
    void openWindow (int mod, bool explain);
    void closeWindow();

    RGVProcessor& proc;
    RGVLook look;
    juce::TooltipWindow tooltipWindow { this, 500 };
    int current = 0;
    juce::TextButton tabs[RGV::NumCh];
    std::vector<std::unique_ptr<ModuleCard>> cards;
    std::unique_ptr<Strip> strips[RGV::NumCh];
    std::unique_ptr<MeterBar> masterMeter;
    juce::Image bgImage, faceImage;

    // barra de presets
    std::vector<std::unique_ptr<juce::TextButton>> presetBtns;
    juce::TextButton savedBtn { "SALVOS" }, prevBtn { "<" }, nextBtn { ">" }, randomBtn { "RANDOM" }, saveBtn { "SALVAR" };
    juce::Label countLbl;
    std::vector<std::vector<float>> hist[RGV::NumCh];
    std::vector<float> baseSnap[RGV::NumCh];
    int histIdx[RGV::NumCh] { -1, -1, -1 };
    int activePreset[RGV::NumCh] { -1, -1, -1 };
    juce::Random rng;

    // analise da voz
    juce::TextButton analyzeBtn { "ANALISAR" }, applyBtn { "APLICAR" }, undoBtn { "DESFAZER" };
    Suggestion sug;
    std::vector<float> undoSnap;
    juce::String statusNote;

    std::unique_ptr<EffectWindow> fxWin;
    juce::Rectangle<int> rFace, rAna, rGrid, rMix, rBar, rGraph, rText, rOverlay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RGVEditor)
};
