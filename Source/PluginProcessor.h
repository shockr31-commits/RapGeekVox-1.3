#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "Chain.h"
#include "Analyzer.h"

class RGVProcessor : public juce::AudioProcessor
{
public:
    RGVProcessor();
    ~RGVProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Rap Geek Vox"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meter[4] {};   // 0..2 = canais, 3 = saida geral
    std::atomic<float> compGr[3] {};
    VoiceAnalyzer analyzer[RGV::NumCh];

private:
    Chain chains[RGV::NumCh];
    juce::AudioBuffer<float> chBuf[RGV::NumCh];
    juce::AudioBuffer<float> mixBuf;
    float lastGL[RGV::NumCh] { 1.f, 1.f, 1.f }, lastGR[RGV::NumCh] { 1.f, 1.f, 1.f };

    std::atomic<float>* vals[RGV::NumCh][RGV::NumMod][8] {};
    std::atomic<float>* onP[RGV::NumCh][RGV::NumMod] {};
    std::atomic<float>* volP[RGV::NumCh] {};
    std::atomic<float>* panP[RGV::NumCh] {};
    std::atomic<float>* muteP[RGV::NumCh] {};
    std::atomic<float>* soloP[RGV::NumCh] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RGVProcessor)
};
