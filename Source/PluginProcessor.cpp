#include "PluginProcessor.h"
#include "PluginEditor.h"

//                 name        desc                                                   lo   mid  hi   thr  ratio atk rel  tape diode body width rev  exp  lufs
const StyleProfile ResonanzMasterAudioProcessor::styles[8] = {
    { "Universal", "Dinamica natural e equilibrio tonal.",                           0.5f, 0.0f, 0.8f, -14, 2.0f, 15, 150, 0.6f, 0.10f, 0.00f, 1.05f, 0.00f, 0.0f, -11.0f },
    { "Fire",      "Graves incisivos e clareza nos medios.",                         2.5f, 1.5f, 0.5f, -16, 3.0f, 10, 120, 0.9f, 0.25f, 0.35f, 1.00f, 0.00f, 0.0f,  -9.5f },
    { "Clarity",   "Agudos impecaveis com expansao dinamica leve.",                 -0.5f, 0.5f, 2.8f, -12, 1.6f, 20, 200, 0.3f, 0.05f, 0.00f, 1.10f, 0.00f, 0.25f,-11.5f },
    { "Tape",      "Saturacao acolhedora com dinamica analogica.",                   1.2f,-0.5f,-1.0f, -15, 2.2f, 25, 250, 1.8f, 0.05f, 0.10f, 0.95f, 0.00f, 0.0f, -10.5f },
    { "Natural",   "Dinamica equilibrada e compressao sutil.",                       0.2f, 0.0f, 0.3f, -10, 1.4f, 30, 300, 0.3f, 0.00f, 0.00f, 1.00f, 0.00f, 0.0f, -13.0f },
    { "Spatial",   "Reverberacao atmosferica e largura de estereo aprimorada.",      0.3f,-0.5f, 1.5f, -14, 2.0f, 20, 220, 0.5f, 0.05f, 0.00f, 1.45f, 0.14f, 0.0f, -11.5f },
    { "Cinematic", "Saturacao intensa e distorcao harmonica.",                       2.0f, 1.0f, 1.0f, -18, 3.5f,  8, 180, 2.4f, 0.55f, 0.20f, 1.20f, 0.05f, 0.0f,  -9.0f },
    { "Punch",     "Graves dinamicos combinados com agudos reforcados.",             2.2f,-1.0f, 2.2f, -15, 3.0f, 30, 100, 0.8f, 0.15f, 0.30f, 1.05f, 0.00f, 0.15f, -9.5f },
};

ResonanzMasterAudioProcessor::ResonanzMasterAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanzMasterAudioProcessor::createLayout()
{
    juce::StringArray names; for (auto& s : styles) names.add (s.name);
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "style", 1 }, "Style", names, 0));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "amount", 1 }, "Intensity", 0.0f, 100.0f, 70.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "loudness", 1 }, "Loudness Offset", -6.0f, 6.0f, 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "ceiling", 1 }, "Ceiling", -3.0f, 0.0f, -1.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool>  (juce::ParameterID { "auto", 1 }, "Auto Master", true));
    p.push_back (std::make_unique<juce::AudioParameterBool>  (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return { p.begin(), p.end() };
}

bool ResonanzMasterAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono()) && out == l.getMainInputChannelSet();
}

void ResonanzMasterAudioProcessor::prepareToPlay (double sampleRate, int block)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec mono { sr, (juce::uint32) block, 1 };
    for (int c = 0; c < 2; ++c)
    {
        for (auto* f : { &lowShelf[c], &midPeak[c], &highShelf[c], &hpf[c], &analyseLow[c], &analyseHigh[c] }) { f->prepare (mono); f->reset(); }
        hpf[c].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 25.0);
        analyseLow[c].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 200.0);
        analyseHigh[c].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 4000.0);
        diode[c].prepare (sr * 2.0); diode[c].setCutoff (14000.0);
        tape[c].prepare (sr * 2.0);
        body[c].prepare (sr);
    }
    comp.prepare (sr);
    limiter.prepare (sr, 2);
    oversampling.initProcessing ((size_t) block);
    reverb.prepare ({ sr, (juce::uint32) block, 2 });
    dryBuf.setSize (2, block);
    setLatencySamples (limiter.latency() + (int) oversampling.getLatencyInSamples());
    lastStyle = -1;
}

void ResonanzMasterAudioProcessor::updateFilters (const StyleProfile& s, float k)
{
    for (int c = 0; c < 2; ++c)
    {
        lowShelf[c].coefficients  = juce::dsp::IIR::Coefficients<float>::makeLowShelf  (sr, 110.0, 0.7f, juce::Decibels::decibelsToGain ((s.lowShelfDb  + tiltLowDb)  * k));
        midPeak[c].coefficients   = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 1800.0, 0.8f, juce::Decibels::decibelsToGain (s.midDb * k));
        highShelf[c].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighShelf (sr, 8000.0, 0.7f, juce::Decibels::decibelsToGain ((s.highShelfDb + tiltHighDb) * k));
    }
    comp.set (s.compThr, 1.0f + (s.compRatio - 1.0f) * k, s.compAtk, s.compRel);
    juce::dsp::Reverb::Parameters rp; rp.roomSize = 0.75f; rp.damping = 0.45f; rp.width = 1.0f;
    rp.wetLevel = s.reverbMix * k; rp.dryLevel = 1.0f; reverb.setParameters (rp);
}

void ResonanzMasterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, getTotalNumInputChannels()), N = buffer.getNumSamples();
    for (int c = numCh; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, N);

    // input sanitize
    for (int c = 0; c < numCh; ++c) { auto* d = buffer.getWritePointer (c); for (int n = 0; n < N; ++n) d[n] = rz::sanitize (d[n]); }
    meterIn = juce::Decibels::gainToDecibels (buffer.getMagnitude (0, N), -100.0f);

    const int styleIdx = (int) apvts.getRawParameterValue ("style")->load();
    const float k = apvts.getRawParameterValue ("amount")->load() / 100.0f;
    const float ceiling = apvts.getRawParameterValue ("ceiling")->load();
    const bool autoOn = apvts.getRawParameterValue ("auto")->load() > 0.5f;
    const bool bypass = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    const auto& s = styles[juce::jlimit (0, 7, styleIdx)];

    if (! bypass)
    {
        // ---------- 1. Auto analysis (spectral balance + loudness) ----------
        float le = 0, he = 0, te = 0;
        for (int c = 0; c < numCh; ++c)
        {
            const auto* d = buffer.getReadPointer (c);
            for (int n = 0; n < N; ++n)
            {
                const float l = analyseLow[c].processSample (d[n]), h = analyseHigh[c].processSample (d[n]);
                le += l * l; he += h * h; te += d[n] * d[n];
            }
        }
        const float a = 0.995f;
        lowEnergy = rz::sanitize (a * lowEnergy + (1 - a) * le) + 1e-9f;
        highEnergy = rz::sanitize (a * highEnergy + (1 - a) * he) + 1e-9f;
        totalEnergy = rz::sanitize (a * totalEnergy + (1 - a) * te) + 1e-9f;
        if (autoOn)
        {
            // reference balance: low ~ 0.35, high ~ 0.08 of total energy
            const float lowRatioDb  = 10.0f * std::log10 (lowEnergy / totalEnergy / 0.35f);
            const float highRatioDb = 10.0f * std::log10 (highEnergy / totalEnergy / 0.08f);
            tiltLowDb  = juce::jlimit (-4.0f, 4.0f, 0.98f * tiltLowDb  + 0.02f * (-0.5f * lowRatioDb));
            tiltHighDb = juce::jlimit (-4.0f, 4.0f, 0.98f * tiltHighDb + 0.02f * (-0.5f * highRatioDb));
        }
        else tiltLowDb = tiltHighDb = 0.0f;

        if (styleIdx != lastStyle || std::abs (k - lastAmount) > 1e-3f || ++filterCounter > 16)
        { updateFilters (s, k); lastStyle = styleIdx; lastAmount = k; filterCounter = 0; }

        // ---------- 2. Corrective + style EQ, body resonance ----------
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            for (int n = 0; n < N; ++n)
            {
                float x = hpf[c].processSample (d[n]);
                x = lowShelf[c].processSample (x); x = midPeak[c].processSample (x); x = highShelf[c].processSample (x);
                x += body[c].process (x) * s.bodyMix * k;
                d[n] = rz::sanitize (x);
            }
        }

        // ---------- 3. Physical-model saturation at 4x oversampling ----------
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) N);
        auto up = oversampling.processSamplesUp (block);
        const float drive = 0.5f + s.tapeDrive * k, dmix = s.diodeMix * k;
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t n = 0; n < up.getNumSamples(); ++n)
            {
                float x = d[n];
                const float t = tape[c].process (x, drive);
                x = x + (t - x) * juce::jmin (1.0f, s.tapeDrive * k * 0.6f);
                const float dc = diode[c].process (x * 2.0f) * 0.5f / 0.35f;
                d[n] = rz::sanitize (x + (dc - x) * dmix);
            }
        }
        oversampling.processSamplesDown (block);

        // ---------- 4. Glue compression / light expansion ----------
        for (int n = 0; n < N; ++n)
        {
            float lvl = 0; for (int c = 0; c < numCh; ++c) lvl = juce::jmax (lvl, std::abs (buffer.getSample (c, n)));
            float g = comp.gainFor (lvl);
            if (s.expand > 0) g *= 1.0f + s.expand * k * juce::jlimit (0.0f, 1.0f, comp.getGR() / 6.0f) * 0.15f;
            for (int c = 0; c < numCh; ++c) buffer.setSample (c, n, buffer.getSample (c, n) * g);
        }

        // ---------- 5. Stereo width (M/S) + space ----------
        if (numCh == 2)
        {
            const float w = 1.0f + (s.width - 1.0f) * k;
            auto* L = buffer.getWritePointer (0); auto* R = buffer.getWritePointer (1);
            for (int n = 0; n < N; ++n) { const float m = 0.5f * (L[n] + R[n]), sd = 0.5f * (L[n] - R[n]) * w; L[n] = m + sd; R[n] = m - sd; }
            if (s.reverbMix > 0.0f) { juce::dsp::AudioBlock<float> b (buffer); juce::dsp::ProcessContextReplacing<float> ctx (b); reverb.process (ctx); }
        }

        // ---------- 6. Auto loudness (RMS-based LUFS approximation) ----------
        const float rmsDb = 10.0f * std::log10 (totalEnergy / juce::jmax (1, N * numCh)) - 0.7f;
        const float target = s.targetLufs + apvts.getRawParameterValue ("loudness")->load();
        if (autoOn && rmsDb > -60.0f)
            autoGainDb = juce::jlimit (-12.0f, 18.0f, 0.995f * autoGainDb + 0.005f * (target - rmsDb));
        buffer.applyGain (juce::Decibels::decibelsToGain (autoOn ? autoGainDb : 0.0f));
        meterAutoGain = autoGainDb;
    }

    // ---------- 7. Safety limiter + clipper (always on) ----------
    limiter.process (buffer, ceiling);
    meterGR = limiter.getGR();

    // ---------- 8. Final NaN / Inf / denormal protection ----------
    const float ceilG = juce::Decibels::decibelsToGain (ceiling);
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        auto* d = buffer.getWritePointer (c);
        for (int n = 0; n < N; ++n) d[n] = juce::jlimit (-ceilG, ceilG, rz::sanitize (d[n]));
    }
    meterOut = juce::Decibels::gainToDecibels (buffer.getMagnitude (0, N), -100.0f);
}

void ResonanzMasterAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{ if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest); }
void ResonanzMasterAudioProcessor::setStateInformation (const void* data, int size)
{ if (auto xml = getXmlFromBinary (data, size)) apvts.replaceState (juce::ValueTree::fromXml (*xml)); }

juce::AudioProcessorEditor* ResonanzMasterAudioProcessor::createEditor() { return new ResonanzMasterAudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanzMasterAudioProcessor(); }
