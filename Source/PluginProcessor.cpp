#include "PluginProcessor.h"
#include "PluginEditor.h"

RGVProcessor::RGVProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Main",    juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Backing", juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Ad-Libs", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Out",     juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RAPGEEKVOX", RGV::makeLayout())
{
    for (int c = 0; c < RGV::NumCh; ++c)
    {
        volP[c]  = apvts.getRawParameterValue (RGV::ctl (c, "vol"));
        panP[c]  = apvts.getRawParameterValue (RGV::ctl (c, "pan"));
        muteP[c] = apvts.getRawParameterValue (RGV::ctl (c, "mute"));
        soloP[c] = apvts.getRawParameterValue (RGV::ctl (c, "solo"));
        for (int m = 0; m < RGV::NumMod; ++m)
        {
            const auto& mod = RGV::modules()[(size_t) m];
            onP[c][m] = apvts.getRawParameterValue (RGV::onId (c, mod.id));
            for (size_t k = 0; k < mod.p.size(); ++k)
                vals[c][m][k] = apvts.getRawParameterValue (RGV::pid (c, mod.id, mod.p[k].id));
        }
    }
}

bool RGVProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (const auto& in : l.inputBuses)
        if (! in.isDisabled() && in != juce::AudioChannelSet::stereo())
            return false;
    return true;
}

void RGVProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int n = juce::jmax (64, samplesPerBlock);
    for (int c = 0; c < RGV::NumCh; ++c)
    {
        chains[c].prepare (sampleRate, n);
        chBuf[c].setSize (2, n);
        chBuf[c].clear();
        analyzer[c].prepare (sampleRate);
    }
    mixBuf.setSize (2, n);
}

void RGVProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    if (n > mixBuf.getNumSamples())   // so acontece se o host mandar um bloco maior que o previsto
    {
        for (auto& b : chBuf) b.setSize (2, n, false, false, true);
        mixBuf.setSize (2, n, false, false, true);
    }

    // 1) copia as entradas (Main, Backing, Ad-Libs) antes de mexer na saida
    bool active[RGV::NumCh] {};
    for (int c = 0; c < RGV::NumCh && c < getBusCount (true); ++c)
    {
        auto bus = getBusBuffer (buffer, true, c);
        if (bus.getNumChannels() == 0) continue;
        chBuf[c].copyFrom (0, 0, bus, 0, 0, n);
        chBuf[c].copyFrom (1, 0, bus, bus.getNumChannels() > 1 ? 1 : 0, 0, n);
        active[c] = true;
    }

    for (int c = 0; c < RGV::NumCh; ++c)
        if (active[c]) analyzer[c].pushStereo (chBuf[c].getReadPointer (0), chBuf[c].getReadPointer (1), n);

    mixBuf.clear (0, n);
    bool anySolo = false;
    for (int c = 0; c < RGV::NumCh; ++c) anySolo = anySolo || soloP[c]->load() > 0.5f;

    for (int c = 0; c < RGV::NumCh; ++c)
    {
        const bool audible = active[c] && muteP[c]->load() < 0.5f && (! anySolo || soloP[c]->load() > 0.5f);
        if (! audible) { meter[c].store (meter[c].load() * 0.9f); compGr[c].store (0.f); continue; }

        Snap s;
        for (int m = 0; m < RGV::NumMod; ++m)
        {
            s.on[m] = onP[c][m]->load() > 0.5f;
            for (size_t k = 0; k < RGV::modules()[(size_t) m].p.size(); ++k)
                s.p[m][k] = vals[c][m][k]->load();
        }

        float* L = chBuf[c].getWritePointer (0);
        float* R = chBuf[c].getWritePointer (1);
        chains[c].process (L, R, n, s);
        compGr[c].store (chains[c].grDb.load());

        // volume e pan (equal power: no centro cada lado fica com ganho 1)
        const float g = juce::Decibels::decibelsToGain (volP[c]->load());
        const float ang = (panP[c]->load() + 1.f) * juce::MathConstants<float>::pi * 0.25f;
        const float tgL = g * std::cos (ang) * 1.41421356f, tgR = g * std::sin (ang) * 1.41421356f;
        float* oL = mixBuf.getWritePointer (0);
        float* oR = mixBuf.getWritePointer (1);
        float peak = 0.f;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) / (float) n;
            const float gl = lastGL[c] + (tgL - lastGL[c]) * t, gr = lastGR[c] + (tgR - lastGR[c]) * t;
            const float yl = L[i] * gl, yr = R[i] * gr;
            oL[i] += yl; oR[i] += yr;
            peak = std::max (peak, std::max (std::abs (yl), std::abs (yr)));
        }
        lastGL[c] = tgL; lastGR[c] = tgR;
        meter[c].store (std::max (peak, meter[c].load() * 0.92f));
    }

    // 2) saida geral
    auto out = getBusBuffer (buffer, false, 0);
    out.clear();
    float mp = 0.f;
    for (int ch = 0; ch < out.getNumChannels() && ch < 2; ++ch)
    {
        out.copyFrom (ch, 0, mixBuf, ch, 0, n);
        mp = std::max (mp, out.getMagnitude (ch, 0, n));
    }
    meter[3].store (std::max (mp, meter[3].load() * 0.92f));
}

juce::AudioProcessorEditor* RGVProcessor::createEditor() { return new RGVEditor (*this); }

void RGVProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void RGVProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RGVProcessor(); }
