#pragma once
#include <JuceHeader.h>
#include "DSP.h"

struct StyleProfile
{
    const char* name; const char* description;
    float lowShelfDb, midDb, highShelfDb;   // tonal target
    float compThr, compRatio, compAtk, compRel;
    float tapeDrive, diodeMix, bodyMix;     // physical models
    float width, reverbMix, expand, targetLufs;
};

class ResonanzMasterAudioProcessor : public juce::AudioProcessor
{
public:
    ResonanzMasterAudioProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Resonanz Master"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static const StyleProfile styles[8];
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterIn { -100 }, meterOut { -100 }, meterGR { 0 }, meterAutoGain { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateFilters (const StyleProfile&, float amount);

    double sr = 44100.0;
    using Filter = juce::dsp::IIR::Filter<float>;
    Filter lowShelf[2], midPeak[2], highShelf[2], hpf[2], analyseLow[2], analyseHigh[2];
    rz::DiodeClipperModel diode[2];
    rz::TapeModel tape[2];
    rz::ModalBody body[2];
    rz::Compressor comp;
    rz::SafetyLimiter limiter;
    juce::dsp::Reverb reverb;
    juce::dsp::Oversampling<float> oversampling { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };

    // auto-mastering analysis state
    float lowEnergy = 1e-4f, highEnergy = 1e-4f, totalEnergy = 1e-4f;
    float autoGainDb = 0.0f, tiltLowDb = 0.0f, tiltHighDb = 0.0f;
    int lastStyle = -1; float lastAmount = -1; int filterCounter = 0;
    juce::AudioBuffer<float> dryBuf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanzMasterAudioProcessor)
};
