#pragma once
#include <JuceHeader.h>
#include <cmath>

namespace rz
{
inline float sanitize (float x) noexcept
{
    if (! std::isfinite (x)) return 0.0f;
    if (std::abs (x) < 1.0e-20f) return 0.0f; // denormal flush
    return x;
}

// ---------------------------------------------------------------------------
// Physical model 1: diode-pair clipper circuit (R-C + antiparallel diodes),
// solved per sample with trapezoidal integration + Newton-Raphson.
// dV/dt = (Vin - V)/(R*C) - 2*Is/C * sinh(V/Vt)
// ---------------------------------------------------------------------------
class DiodeClipperModel
{
public:
    void prepare (double sr) { fs = sr; reset(); }
    void reset() { v = 0.0; xPrev = 0.0; }
    void setCutoff (double hz) { rc = 1.0 / (2.0 * juce::MathConstants<double>::pi * hz); }

    float process (float inF) noexcept
    {
        const double in = inF, T = 1.0 / fs, Is = 2.52e-9, Vt = 0.02585, C = 10e-9;
        const double a = T / (2.0 * rc), b = T * Is / C;
        const double fPrev = (xPrev - v) / rc - 2.0 * Is / C * std::sinh (v / Vt);
        double y = v;
        for (int i = 0; i < 6; ++i)
        {
            const double s = std::sinh (y / Vt), c = std::cosh (y / Vt);
            const double g  = y - v - (T * 0.5) * (fPrev + (in - y) / rc) + b * s;
            const double dg = 1.0 + a + b * c / Vt;
            const double step = g / dg;
            y -= step;
            if (std::abs (step) < 1.0e-9) break;
        }
        if (! std::isfinite (y)) y = 0.0;
        v = juce::jlimit (-2.0, 2.0, y);
        xPrev = in;
        return (float) v;
    }
private:
    double fs = 44100.0, rc = 1.0 / (2.0 * 3.14159 * 12000.0), v = 0.0, xPrev = 0.0;
};

// ---------------------------------------------------------------------------
// Physical model 2: magnetic tape — Langevin-based hysteresis (simplified
// Jiles-Atherton) with head-gap loss low-pass and wow-free bias.
// ---------------------------------------------------------------------------
class TapeModel
{
public:
    void prepare (double sr) { fs = sr; reset(); lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 16000.0)); }
    void reset() { M = 0.0; Hprev = 0.0; lp.reset(); }
    float process (float x, float drive) noexcept
    {
        const double Ms = 1.0, a = 0.5, k = 0.45, c = 0.15, alpha = 1.6e-3;
        const double H = x * drive;
        const double dH = H - Hprev;
        const double He = H + alpha * M;
        const double q = He / a;
        const double Man = std::abs (q) < 1e-4 ? q / 3.0 : (1.0 / std::tanh (q) - 1.0 / q); // Langevin
        const double delta = dH >= 0.0 ? 1.0 : -1.0;
        double dM = ((Ms * Man - M) / (delta * k - alpha * (Ms * Man - M) + 1e-9)) * dH * (1.0 - c) + c * Ms * dH * 0.3;
        if (! std::isfinite (dM)) dM = 0.0;
        M = juce::jlimit (-1.2, 1.2, M + dM);
        Hprev = H;
        const float out = (float) (0.6 * M + 0.4 * Ms * Man) / juce::jmax (0.3f, drive * 0.5f);
        return lp.processSingleSampleRaw (out);
    }
private:
    double fs = 44100.0, M = 0.0, Hprev = 0.0;
    juce::IIRFilter lp;
};

// ---------------------------------------------------------------------------
// Physical model 3: modal resonator bank (mass-spring-damper body) used to
// excite low-end "body" resonance for Fire/Punch.
// ---------------------------------------------------------------------------
class ModalBody
{
public:
    void prepare (double sr)
    {
        const double freqs[3] = { 48.0, 82.0, 130.0 }, damps[3] = { 0.9965, 0.9955, 0.994 };
        for (int i = 0; i < 3; ++i)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * freqs[i] / sr;
            a1[i] = 2.0 * damps[i] * std::cos (w); a2[i] = -damps[i] * damps[i];
            y1[i] = y2[i] = 0.0;
        }
    }
    float process (float x) noexcept
    {
        double sum = 0.0;
        for (int i = 0; i < 3; ++i)
        {
            const double y = 0.004 * x + a1[i] * y1[i] + a2[i] * y2[i];
            y2[i] = sanitize ((float) y1[i]); y1[i] = sanitize ((float) y);
            sum += y;
        }
        return (float) sum;
    }
private:
    double a1[3]{}, a2[3]{}, y1[3]{}, y2[3]{};
};

// Envelope-follower compressor (feed-forward, soft knee)
class Compressor
{
public:
    void prepare (double sr) { fs = sr; env = 0.0f; }
    void set (float thrDb, float ratio_, float atkMs, float relMs)
    {
        thr = thrDb; ratio = ratio_;
        atk = std::exp (-1.0f / (0.001f * atkMs * (float) fs));
        rel = std::exp (-1.0f / (0.001f * relMs * (float) fs));
    }
    float gainFor (float level) noexcept
    {
        const float db = juce::Decibels::gainToDecibels (level, -120.0f);
        const float knee = 6.0f; float over = db - thr, gr = 0.0f;
        if (over > knee * 0.5f) gr = over * (1.0f - 1.0f / ratio);
        else if (over > -knee * 0.5f) { const float t = over + knee * 0.5f; gr = (1.0f - 1.0f / ratio) * t * t / (2.0f * knee); }
        env = gr > env ? atk * env + (1 - atk) * gr : rel * env + (1 - rel) * gr;
        env = sanitize (env);
        return juce::Decibels::decibelsToGain (-env);
    }
    float getGR() const { return env; }
private:
    double fs = 44100.0; float thr = -12, ratio = 2, atk = 0.9f, rel = 0.99f, env = 0;
};

// Lookahead brickwall limiter + final soft clipper (safety stage)
class SafetyLimiter
{
public:
    void prepare (double sr, int channels)
    {
        look = juce::jmax (1, (int) (sr * 0.0015));
        buf.setSize (channels, look + 1); buf.clear(); pos = 0; gain = 1.0f;
        rel = std::exp (-1.0f / (0.08f * (float) sr));
    }
    int latency() const { return look; }
    void process (juce::AudioBuffer<float>& b, float ceilingDb) noexcept
    {
        const float ceil = juce::Decibels::decibelsToGain (ceilingDb);
        const int nCh = juce::jmin (b.getNumChannels(), buf.getNumChannels());
        for (int n = 0; n < b.getNumSamples(); ++n)
        {
            float peak = 0.0f;
            for (int c = 0; c < nCh; ++c) peak = juce::jmax (peak, std::abs (b.getSample (c, n)));
            const float target = peak > ceil ? ceil / peak : 1.0f;
            gain = target < gain ? target : rel * gain + (1.0f - rel) * target;
            for (int c = 0; c < nCh; ++c)
            {
                const float delayed = buf.getSample (c, pos);
                buf.setSample (c, pos, b.getSample (c, n));
                float y = delayed * gain;
                // soft clipper safety (tanh knee above 90% of ceiling)
                const float knee = ceil * 0.9f;
                if (std::abs (y) > knee)
                {
                    const float s = y > 0 ? 1.0f : -1.0f;
                    y = s * (knee + (ceil - knee) * std::tanh ((std::abs (y) - knee) / (ceil - knee)));
                }
                b.setSample (c, n, juce::jlimit (-ceil, ceil, sanitize (y)));
            }
            pos = (pos + 1) % (look + 1);
        }
    }
    float getGR() const { return juce::Decibels::gainToDecibels (gain); }
private:
    juce::AudioBuffer<float> buf; int look = 64, pos = 0; float gain = 1, rel = 0.999f;
};
} // namespace rz
