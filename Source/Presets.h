#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"

// Presets prontos, aleatorizador, historico e presets do usuario.
namespace RGVPreset
{
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Def { const char* name; const char* spec; };
    struct Slot { juce::String id; int mod; };

    // spec: "modulo.parametro=valor;..."  (modulo.on=1 liga, =0 desliga)
    inline const std::vector<Def>& builtin (int ch)
    {
        static const std::vector<Def> mainP = {
            { "Epic Vocal",  "eq.low=1;eq.midf=3500;eq.midg=2.5;eq.high=3;comp.thresh=-24;comp.ratio=4;comp.makeup=4;sat.on=1;sat.drive=6;sat.mix=.3;dbl.on=1;dbl.mix=.25;dbl.detune=12;rev.on=1;rev.size=.65;rev.mix=.22;dly.on=1;dly.mix=.12;dly.time=380;dly.fb=.35" },
            { "Aggressive",  "eq.midf=2500;eq.midg=3;eq.high=2;comp.thresh=-28;comp.ratio=6;comp.attack=5;comp.makeup=6;sat.on=1;sat.drive=12;sat.mix=.45;rev.on=0;dly.on=0;lim.gain=2" },
            { "Melodic",     "eq.low=1.5;eq.midf=4500;eq.midg=2;eq.high=3.5;comp.thresh=-18;comp.ratio=2.8;comp.release=180;deess.amount=.6;sat.drive=2;sat.mix=.15;dbl.on=1;dbl.mix=.2;rev.on=1;rev.size=.55;rev.mix=.2;dly.on=1;dly.mix=.15;dly.time=300" },
            { "Dark",        "eq.low=3;eq.midf=800;eq.midg=-2;eq.high=-5;comp.thresh=-22;comp.ratio=3.5;sat.on=1;sat.drive=8;sat.tone=6000;sat.mix=.35;rev.on=1;rev.size=.7;rev.damp=.8;rev.mix=.25;dly.on=0" },
            { "Clean",       "eq.midg=1;eq.high=1.5;comp.thresh=-16;comp.ratio=2.5;sat.on=0;dbl.on=0;rev.on=0;dly.on=0" },
            { "Powerful",    "eq.low=2;eq.midf=3000;eq.midg=3.5;eq.high=2.5;comp.thresh=-26;comp.ratio=5;comp.makeup=5;sat.on=1;sat.drive=7;sat.mix=.3;dbl.on=1;dbl.mix=.2;rev.on=1;rev.mix=.12;lim.gain=2" } };
        static const std::vector<Def> backP = {
            { "Wide Backings", "dbl.on=1;dbl.detune=18;dbl.width=1;dbl.mix=.55;eq.low=-3;eq.midf=3500;eq.midg=1.5;comp.thresh=-22;rev.on=1;rev.size=.6;rev.mix=.25;sat.on=0" },
            { "Harmonized",    "dbl.on=1;dbl.detune=25;dbl.width=.9;dbl.mix=.5;eq.high=3;comp.ratio=3;rev.on=1;rev.mix=.22;dly.on=1;dly.mix=.12;dly.time=420" },
            { "Atmospheric",   "rev.on=1;rev.size=.9;rev.damp=.6;rev.mix=.5;dly.on=1;dly.time=520;dly.fb=.5;dly.mix=.3;eq.low=-4;eq.high=2;dbl.on=1;dbl.mix=.3" },
            { "Layered",       "dbl.on=1;dbl.mix=.45;dbl.detune=14;comp.thresh=-24;comp.ratio=4;eq.midf=2500;eq.midg=2;sat.on=1;sat.drive=4;sat.mix=.2;rev.mix=.15" },
            { "Choir",         "dbl.on=1;dbl.detune=35;dbl.width=1;dbl.mix=.7;rev.on=1;rev.size=.85;rev.mix=.45;eq.low=-5;eq.high=3;comp.ratio=2.5;sat.on=0" } };
        static const std::vector<Def> adP = {
            { "Echo",        "dly.on=1;dly.time=350;dly.fb=.55;dly.mix=.4;rev.on=1;rev.mix=.25;eq.low=-4;eq.midf=3500;eq.midg=2;sat.on=0" },
            { "Distorted",   "sat.on=1;sat.drive=18;sat.tone=5000;sat.mix=.7;eq.midf=1800;eq.midg=3;comp.thresh=-28;comp.ratio=6;rev.on=0;dly.on=1;dly.mix=.15" },
            { "Wide",        "dbl.on=1;dbl.detune=22;dbl.width=1;dbl.mix=.6;rev.on=1;rev.size=.6;rev.mix=.3;dly.on=1;dly.mix=.2;eq.low=-4;eq.high=4" },
            { "Atmospheric", "rev.on=1;rev.size=.95;rev.damp=.5;rev.mix=.55;dly.on=1;dly.time=600;dly.fb=.55;dly.mix=.35;eq.low=-5;eq.high=2" },
            { "Aggressive",  "sat.on=1;sat.drive=14;sat.mix=.5;comp.thresh=-30;comp.ratio=8;comp.makeup=7;eq.midf=2800;eq.midg=4;rev.on=1;rev.mix=.1;dly.on=1;dly.mix=.15" },
            { "Telefone",    "eq.low=-12;eq.midf=1500;eq.midq=1.5;eq.midg=6;eq.high=-8;sat.on=1;sat.drive=10;sat.tone=4000;sat.mix=.6;rev.on=0;dly.on=1;dly.mix=.2" } };
        return ch == RGV::Main ? mainP : ch == RGV::Back ? backP : adP;
    }

    inline int modIndex (const juce::String& id)
    {
        for (size_t i = 0; i < RGV::modules().size(); ++i) if (id == RGV::modules()[i].id) return (int) i;
        return -1;
    }

    inline bool locked (APVTS& a, int ch, int m)
    {
        auto* r = a.getRawParameterValue (RGV::lockId (ch, RGV::modules()[(size_t) m].id));
        return r != nullptr && r->load() > 0.5f;
    }

    inline void setReal (APVTS& a, const juce::String& id, float v)
    {
        if (auto* p = a.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }

    inline std::vector<Slot> slots (int ch)
    {
        std::vector<Slot> s;
        for (int m = 0; m < RGV::NumMod; ++m)
        {
            const auto& mod = RGV::modules()[(size_t) m];
            s.push_back ({ RGV::onId (ch, mod.id), m });
            for (const auto& p : mod.p) s.push_back ({ RGV::pid (ch, mod.id, p.id), m });
        }
        return s;
    }

    inline void resetChannel (APVTS& a, int ch, bool skipLocked)
    {
        for (int m = 0; m < RGV::NumMod; ++m)
        {
            if (skipLocked && locked (a, ch, m)) continue;
            const auto& mod = RGV::modules()[(size_t) m];
            setReal (a, RGV::onId (ch, mod.id), RGV::defaultOn (ch, m) ? 1.f : 0.f);
            for (const auto& p : mod.p) setReal (a, RGV::pid (ch, mod.id, p.id), p.def);
        }
    }

    inline void applySpec (APVTS& a, int ch, const juce::String& spec, bool skipLocked)
    {
        for (const auto& tok : juce::StringArray::fromTokens (spec, ";", ""))
        {
            const auto key = tok.upToFirstOccurrenceOf ("=", false, false).trim();
            const float v = tok.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
            const int m = modIndex (key.upToFirstOccurrenceOf (".", false, false));
            if (m < 0 || (skipLocked && locked (a, ch, m))) continue;
            const auto par = key.fromFirstOccurrenceOf (".", false, false);
            const auto* mod = &RGV::modules()[(size_t) m];
            setReal (a, par == "on" ? RGV::onId (ch, mod->id) : RGV::pid (ch, mod->id, par.toRawUTF8()), v);
        }
    }

    inline void loadBuiltin (APVTS& a, int ch, int idx)
    {
        resetChannel (a, ch, true);
        applySpec (a, ch, builtin (ch)[(size_t) idx].spec, true);
    }

    inline std::vector<float> snapshot (APVTS& a, int ch)
    {
        std::vector<float> v;
        for (const auto& s : slots (ch)) v.push_back (a.getParameter (s.id)->getValue());
        return v;
    }

    inline void restore (APVTS& a, int ch, const std::vector<float>& v, bool skipLocked)
    {
        const auto sl = slots (ch);
        for (size_t i = 0; i < sl.size() && i < v.size(); ++i)
            if (! (skipLocked && locked (a, ch, sl[i].mod)))
                a.getParameter (sl[i].id)->setValueNotifyingHost (v[i]);
    }

    // Sorteia ao redor do ponto de partida (so modulos destravados). Efeitos criativos podem ligar/desligar.
    inline void randomize (APVTS& a, int ch, const std::vector<float>& base, juce::Random& rng)
    {
        auto gauss = [&rng] { return std::sqrt (-2.f * std::log (std::max (1.0e-6f, rng.nextFloat()))) * std::cos (6.2831853f * rng.nextFloat()); };
        static const float sigma[RGV::NumMod] = { 0.03f, 0.06f, 0.06f, 0.05f, 0.15f, 0.18f, 0.18f, 0.18f, 0.02f };
        const auto sl = slots (ch);
        for (size_t i = 0; i < sl.size() && i < base.size(); ++i)
        {
            const int m = sl[i].mod;
            if (locked (a, ch, m)) continue;
            auto* p = a.getParameter (sl[i].id);
            if (sl[i].id.endsWith ("_on"))
            {
                const bool creative = m == RGV::SAT || m == RGV::DBL || m == RGV::DLY || m == RGV::REV;
                const bool on = base[i] > 0.5f;
                p->setValueNotifyingHost ((creative && rng.nextFloat() < 0.12f) ? (on ? 0.f : 1.f) : base[i]);
            }
            else
                p->setValueNotifyingHost (juce::jlimit (0.f, 1.f, base[i] + gauss() * sigma[m]));
        }
    }

    // ---- presets do usuario (arquivos .rgvpreset)
    inline juce::File dir()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("RapGeekVox").getChildFile ("Presets");
        d.createDirectory();
        return d;
    }
    inline juce::StringArray listUser()
    {
        juce::StringArray n;
        for (const auto& f : dir().findChildFiles (juce::File::findFiles, false, "*.rgvpreset")) n.add (f.getFileNameWithoutExtension());
        n.sort (true);
        return n;
    }
    inline bool saveUser (APVTS& a, int ch, const juce::String& name)
    {
        juce::XmlElement x ("RGVPreset");
        x.setAttribute ("name", name); x.setAttribute ("channel", ch); x.setAttribute ("version", 1);
        for (const auto& s : slots (ch))
        {
            auto* p = a.getParameter (s.id);
            auto* e = x.createNewChildElement ("P");
            e->setAttribute ("id", s.id.substring (2));                       // sem o prefixo do canal
            e->setAttribute ("v", (double) p->convertFrom0to1 (p->getValue()));
        }
        return x.writeTo (dir().getChildFile (juce::File::createLegalFileName (name) + ".rgvpreset"));
    }
    inline bool loadUser (APVTS& a, int ch, const juce::String& name, bool skipLocked)
    {
        auto xml = juce::XmlDocument::parse (dir().getChildFile (juce::File::createLegalFileName (name) + ".rgvpreset"));
        if (xml == nullptr || ! xml->hasTagName ("RGVPreset")) return false;
        const auto sl = slots (ch);
        for (auto* e : xml->getChildIterator())
        {
            const auto id = juce::String (RGV::chPrefix (ch)) + e->getStringAttribute ("id");
            for (const auto& s : sl)
                if (s.id == id && ! (skipLocked && locked (a, ch, s.mod)))
                    setReal (a, id, (float) e->getDoubleAttribute ("v"));
        }
        return true;
    }
}
