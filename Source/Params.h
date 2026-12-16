#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

// Definicao de todos os parametros do plugin (3 canais x 9 modulos).
namespace RGV
{
    enum Ch  { Main = 0, Back, Ad, NumCh };
    enum Mod { CLEAN = 0, EQ, COMP, DEESS, SAT, DBL, DLY, REV, LIM, NumMod };

    inline const char* chPrefix (int c) { static const char* p[] = { "m_", "b_", "a_" }; return p[c]; }
    inline const char* chTitle  (int c) { static const char* t[] = { "MAIN VOCAL", "BACKING VOCALS", "AD-LIBS" }; return t[c]; }

    struct P { const char* id; const char* label; float mn, mx, def, skew; };
    struct M { const char* id; const char* title; juce::uint32 colour; std::vector<P> p; };

    constexpr juce::uint32 kViolet = 0xffa98bff, kPink = 0xffff4d94, kSalmon = 0xffff8f7e;

    inline const std::vector<M>& modules()
    {
        static const std::vector<M> m = {
            { "clean", "CLEAN", kViolet, {
                { "hp",     "Hi-Pass", 20.f, 400.f, 80.f, 0.4f },
                { "gate",   "Thresh", -80.f, -20.f, -60.f, 1.f },
                { "reduce", "Reduce",  0.f, 1.f, 0.4f, 1.f } } },
            { "eq", "EQ", kSalmon, {
                { "low",  "Low",  -12.f, 12.f, 0.f, 1.f },
                { "midf", "Freq", 200.f, 6000.f, 3000.f, 0.4f },
                { "midg", "Gain", -12.f, 12.f, 1.5f, 1.f },
                { "midq", "Q",    0.3f, 8.f, 1.f, 0.5f },
                { "high", "High", -12.f, 12.f, 2.f, 1.f } } },
            { "comp", "COMP", kViolet, {
                { "thresh",  "Thresh", -60.f, 0.f, -20.f, 1.f },
                { "ratio",   "Ratio",  1.f, 20.f, 3.5f, 0.5f },
                { "attack",  "Attack", 1.f, 100.f, 12.f, 0.5f },
                { "release", "Release", 20.f, 500.f, 120.f, 0.5f },
                { "makeup",  "Gain",   0.f, 24.f, 3.f, 1.f } } },
            { "deess", "DE-ESS", kPink, {
                { "freq",   "Freq",   3000.f, 12000.f, 6500.f, 0.6f },
                { "thresh", "Thresh", -50.f, -5.f, -28.f, 1.f },
                { "amount", "Amount", 0.f, 1.f, 0.5f, 1.f } } },
            { "sat", "SATURATE", kSalmon, {
                { "drive", "Drive", 0.f, 24.f, 3.f, 1.f },
                { "tone",  "Tone",  1000.f, 20000.f, 12000.f, 0.4f },
                { "mix",   "Mix",   0.f, 1.f, 0.25f, 1.f } } },
            { "dbl", "DOUBLER", kViolet, {
                { "detune", "Detune", 0.f, 40.f, 10.f, 1.f },
                { "width",  "Width",  0.f, 1.f, 0.7f, 1.f },
                { "mix",    "Mix",    0.f, 1.f, 0.3f, 1.f } } },
            { "dly", "DELAY", kPink, {
                { "time", "Time",     20.f, 1000.f, 280.f, 0.5f },
                { "fb",   "Feedback", 0.f, 0.9f, 0.3f, 1.f },
                { "mix",  "Mix",      0.f, 1.f, 0.2f, 1.f } } },
            { "rev", "REVERB", kSalmon, {
                { "size", "Size", 0.f, 1.f, 0.4f, 1.f },
                { "damp", "Damp", 0.f, 1.f, 0.5f, 1.f },
                { "mix",  "Mix",  0.f, 1.f, 0.15f, 1.f } } },
            { "lim", "LIMITER", kViolet, {
                { "ceil",    "Ceiling", -12.f, 0.f, -1.f, 1.f },
                { "gain",    "Gain",    -12.f, 12.f, 0.f, 1.f },
                { "release", "Release", 1.f, 200.f, 50.f, 0.5f } } }
        };
        return m;
    }

    inline bool defaultOn (int ch, int mod)
    {
        static const bool t[NumCh][NumMod] = {
            { 1, 1, 1, 1, 1, 0, 0, 1, 1 },   // Main
            { 1, 1, 1, 1, 0, 1, 0, 1, 1 },   // Backing
            { 1, 1, 1, 0, 1, 0, 1, 1, 1 } }; // Ad-libs
        return t[ch][mod];
    }

    inline juce::String pid  (int ch, const char* mod, const char* par) { return juce::String (chPrefix (ch)) + mod + "_" + par; }
    inline juce::String onId (int ch, const char* mod)                  { return juce::String (chPrefix (ch)) + mod + "_on"; }
    inline juce::String lockId (int ch, const char* mod)                { return juce::String (chPrefix (ch)) + mod + "_lock"; }
    inline juce::String ctl  (int ch, const char* name)                 { return juce::String (chPrefix (ch)) + name; }

    inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        using F = juce::AudioParameterFloat;
        using B = juce::AudioParameterBool;
        for (int c = 0; c < NumCh; ++c)
        {
            const juce::String nm = juce::String (chTitle (c)) + " ";
            layout.add (std::make_unique<F> (juce::ParameterID { ctl (c, "vol"), 1 }, nm + "Volume",
                        juce::NormalisableRange<float> (-60.f, 12.f, 0.1f), 0.f));
            layout.add (std::make_unique<F> (juce::ParameterID { ctl (c, "pan"), 1 }, nm + "Pan",
                        juce::NormalisableRange<float> (-1.f, 1.f, 0.01f), 0.f));
            layout.add (std::make_unique<B> (juce::ParameterID { ctl (c, "mute"), 1 }, nm + "Mute", false));
            layout.add (std::make_unique<B> (juce::ParameterID { ctl (c, "solo"), 1 }, nm + "Solo", false));
            for (int k = 0; k < NumMod; ++k)
            {
                const auto& mod = modules()[(size_t) k];
                layout.add (std::make_unique<B> (juce::ParameterID { onId (c, mod.id), 1 },
                            nm + mod.title + " On", defaultOn (c, k)));
                layout.add (std::make_unique<B> (juce::ParameterID { lockId (c, mod.id), 1 }, nm + mod.title + " Lock",
                            false, juce::AudioParameterBoolAttributes().withAutomatable (false)));
                for (const auto& p : mod.p)
                    layout.add (std::make_unique<F> (juce::ParameterID { pid (c, mod.id, p.id), 1 },
                                nm + mod.title + " " + p.label,
                                juce::NormalisableRange<float> (p.mn, p.mx, 0.f, p.skew), p.def));
            }
        }
        return layout;
    }
}
