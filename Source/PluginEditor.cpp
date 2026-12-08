#include "PluginEditor.h"

static const juce::Colour bg (0xff0d0f14), panel (0xff171a22), accent (0xffff7a2f), text (0xffe8e6e1);

ResonanzMasterAudioProcessorEditor::ResonanzMasterAudioProcessorEditor (ResonanzMasterAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    lnf.setColour (juce::Slider::rotarySliderFillColourId, accent);
    lnf.setColour (juce::Slider::thumbColourId, accent);
    setLookAndFeel (&lnf);
    for (int i = 0; i < 8; ++i)
    {
        auto& b = styleButtons[i];
        b.setButtonText (ResonanzMasterAudioProcessor::styles[i].name);
        b.setClickingTogglesState (true); b.setRadioGroupId (1001);
        b.setColour (juce::TextButton::buttonColourId, panel);
        b.setColour (juce::TextButton::buttonOnColourId, accent);
        b.setTooltip (ResonanzMasterAudioProcessor::styles[i].description);
        b.onClick = [this, i] { if (auto* prm = proc.apvts.getParameter ("style")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i)); };
        addAndMakeVisible (b);
    }
    auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const char* name)
    {
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
        l.setText (name, juce::dontSendNotification); l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (s); addAndMakeVisible (l);
    };
    setupKnob (amount, amountL, "INTENSITY"); setupKnob (loudness, loudL, "LOUDNESS"); setupKnob (ceiling, ceilL, "CEILING");
    aA = std::make_unique<SA> (proc.apvts, "amount", amount);
    lA = std::make_unique<SA> (proc.apvts, "loudness", loudness);
    cA = std::make_unique<SA> (proc.apvts, "ceiling", ceiling);
    addAndMakeVisible (autoBtn); addAndMakeVisible (bypassBtn);
    autoA = std::make_unique<BA> (proc.apvts, "auto", autoBtn);
    bypA = std::make_unique<BA> (proc.apvts, "bypass", bypassBtn);
    setSize (720, 440);
    startTimerHz (30);
}

ResonanzMasterAudioProcessorEditor::~ResonanzMasterAudioProcessorEditor() { setLookAndFeel (nullptr); }

void ResonanzMasterAudioProcessorEditor::timerCallback()
{
    const int idx = (int) proc.apvts.getRawParameterValue ("style")->load();
    if (! styleButtons[idx].getToggleState()) styleButtons[idx].setToggleState (true, juce::dontSendNotification);
    repaint (0, 330, getWidth(), 110);
}

void ResonanzMasterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (text); g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("RESONANZ MASTER", 24, 16, 400, 32, juce::Justification::left);
    g.setColour (accent); g.setFont (juce::FontOptions (12.0f));
    g.drawText ("PHYSICAL MODELING AUTO MASTERING", 24, 46, 400, 16, juce::Justification::left);
    const int idx = (int) proc.apvts.getRawParameterValue ("style")->load();
    g.setColour (text.withAlpha (0.7f));
    g.drawText (ResonanzMasterAudioProcessor::styles[idx].description, 24, 160, 672, 18, juce::Justification::left);

    auto meter = [&] (int x, const char* name, float db, float lo, float hi)
    {
        g.setColour (panel); g.fillRoundedRectangle ((float) x, 350.f, 150.f, 14.f, 4.f);
        const float t = juce::jlimit (0.f, 1.f, (db - lo) / (hi - lo));
        g.setColour (accent); g.fillRoundedRectangle ((float) x, 350.f, 150.f * t, 14.f, 4.f);
        g.setColour (text); g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String (name) + "  " + juce::String (db, 1) + " dB", x, 370, 160, 16, juce::Justification::left);
    };
    meter (24, "IN", proc.meterIn.load(), -60, 0);
    meter (194, "OUT", proc.meterOut.load(), -60, 0);
    meter (364, "LIMIT GR", -proc.meterGR.load(), 0, 12);
    meter (534, "AUTO GAIN", proc.meterAutoGain.load(), -12, 18);
}

void ResonanzMasterAudioProcessorEditor::resized()
{
    for (int i = 0; i < 8; ++i) styleButtons[i].setBounds (24 + (i % 4) * 170, 76 + (i / 4) * 40, 160, 32);
    amount.setBounds (40, 200, 110, 100);   amountL.setBounds (40, 300, 110, 18);
    loudness.setBounds (190, 200, 110, 100); loudL.setBounds (190, 300, 110, 18);
    ceiling.setBounds (340, 200, 110, 100);  ceilL.setBounds (340, 300, 110, 18);
    autoBtn.setBounds (500, 220, 180, 28); bypassBtn.setBounds (500, 260, 180, 28);
}
