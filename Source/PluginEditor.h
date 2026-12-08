#pragma once
#include "PluginProcessor.h"

class ResonanzMasterAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanzMasterAudioProcessorEditor (ResonanzMasterAudioProcessor&);
    ~ResonanzMasterAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    ResonanzMasterAudioProcessor& proc;
    juce::TextButton styleButtons[8];
    juce::Slider amount, loudness, ceiling;
    juce::Label amountL, loudL, ceilL;
    juce::ToggleButton autoBtn { "Auto Master" }, bypassBtn { "Bypass" };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> aA, lA, cA; std::unique_ptr<BA> autoA, bypA;
    juce::LookAndFeel_V4 lnf;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanzMasterAudioProcessorEditor)
};
