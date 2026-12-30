#pragma once
#include "Common.h"

namespace fx
{
// Head bump, tape saturation, high-frequency loss and dropouts.
class Magnetic
{
public:
    explicit Magnetic (State& s) : on (s, params::magneticOn), type (s, params::magneticType), saturation (s, params::magneticSaturation),
        warmth (s, params::magneticWarmth), mix (s, params::magneticMix), dropouts (s, params::magneticDropouts), stereo (s, params::magneticStereo), hiss (s, params::magneticHiss), head (s, params::magneticBump),
        crosstalk (s, params::magneticCrosstalk), age (s, params::magneticAge) {}

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sr = spec.sampleRate;
        lp.prepare (spec); lp.setType (juce::dsp::StateVariableTPTFilterType::lowpass); lp.setResonance (0.6f);
        amount.reset (sr, 0.03);
        reset();
    }
    void reset() { lp.reset(); dc = {}; bump = {}; gain = { 1, 1 }; target = { 1, 1 }; counter = {}; thin = {}; }

    void process (Buffer& buffer, int n, float magnitude)
    {
        amount.setTargetValue (on.on() ? mix() * juce::jmin (1.0f, magnitude * 4.0f) : 0.0f);
        if (! amount.isSmoothing() && amount.getTargetValue() <= 0.0f) return;

        const auto t = (size_t) juce::jlimit (0, 9, type.index()); // order of the Magnetic Type parameter
        const float bumpHz = std::array<float, 10> { 90, 120, 60, 150, 250, 400, 110, 130, 80, 300 }[t];
        const float bumpAmt = std::array<float, 10> { 0.30f, 0.20f, 0.20f, 0.12f, 0.35f, 0.45f, 0.30f, 0.20f, 0.25f, 0.30f }[t] * magnitude * head() * 2.0f;
        const float open = std::array<float, 10> { 18000, 13000, 20000, 10000, 6000, 4500, 12000, 9000, 14000, 5000 }[t];
        const float dark = std::array<float, 10> { 6000, 4000, 10000, 3200, 2800, 2000, 4500, 2500, 5000, 2600 }[t];
        const float dropScale = std::array<float, 10> { 0.7f, 1.2f, 0.4f, 1.8f, 1.5f, 1.0f, 1.0f, 3.5f, 0.6f, 0.8f }[t];
        const float cutoff = open * std::pow (dark / open, warmth() * magnitude) * (1.0f - 0.5f * age() * magnitude);
        lp.setCutoffFrequency (juce::jmin (cutoff, (float) sr * 0.45f));

        const float drive = 1.0f + 3.0f * saturation() * magnitude * std::array<float, 10> { 1, 1, 1, 1, 1.5f, 1.8f, 1.3f, 1.6f, 0.8f, 1.4f }[t];
        const float thinHz = std::array<float, 10> { 0, 0, 0, 0, 300, 500, 0, 0, 60, 280 }[t];
        const float thinK = onePole (juce::jmax (1.0f, thinHz), sr);
        const float makeup = 1.0f / std::pow (drive, 0.7f);
        const float bias = std::tanh (0.1f);
        const float lowK = onePole (bumpHz * 1.6f, sr), subK = onePole (bumpHz * 0.5f, sr), ramp = onePole (25.0f, sr);
        const float r = 1.0f - juce::MathConstants<float>::twoPi * 12.0f / (float) sr;
        const int channels = juce::jmin (2, buffer.getNumChannels());
        const float dropAmt = (dropouts() + 0.4f * age()) * magnitude * dropScale;
        const float noise = (hiss() * hiss() * 0.02f) * magnitude, bleed = crosstalk() * 0.35f * magnitude;

        for (int i = 0; i < n; ++i)
        {
            const float m = amount.getNextValue();
            for (int c = 0; c < channels; ++c)
            {
                const auto j = (size_t) c;
                if (c == 0 || stereo.on())
                {
                    if (--counter[j] <= 0)
                    {
                        counter[j] = (int) (sr * (0.08 + rng.nextFloat() * 0.3));
                        target[j] = rng.nextFloat() < dropAmt * 0.6f ? 0.3f + rng.nextFloat() * 0.4f : 1.0f;
                    }
                    gain[j] += ramp * (target[j] - gain[j]);
                }
                else { gain[1] = gain[0]; }

                const float dry = buffer.getSample (c, i);
                float in = dry;
                if (channels == 2) in += (buffer.getSample (1 - c, i) - dry) * (c == 0 ? bleed : 0.0f);
                bump[j][0] += lowK * (in - bump[j][0]);
                bump[j][1] += subK * (in - bump[j][1]);
                float x = in + (rng.nextFloat() * 2.0f - 1.0f) * noise + (bump[j][0] - bump[j][1]) * bumpAmt;
                x = (std::tanh (x * drive + 0.1f) - bias) * makeup;
                x = lp.processSample (c, dc[j] (x, r)) * gain[j];
                if (thinHz > 0.0f) { thin[j] += thinK * (x - thin[j]); x -= thin[j]; }
                buffer.setSample (c, i, dry + (x - dry) * m);
            }
        }
    }

private:
    Param on, type, saturation, warmth, mix, dropouts, stereo, hiss, head, crosstalk, age;
    juce::dsp::StateVariableTPTFilter<float> lp;
    std::array<DcBlock, 2> dc;
    std::array<float, 2> thin {};
    std::array<std::array<float, 2>, 2> bump {};
    std::array<float, 2> gain { 1, 1 }, target { 1, 1 };
    std::array<int, 2> counter {};
    juce::LinearSmoothedValue<float> amount;
    juce::Random rng;
    double sr = 44100.0;
};
}
