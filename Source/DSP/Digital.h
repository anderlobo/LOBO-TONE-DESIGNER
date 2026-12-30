#pragma once
#include "Common.h"

namespace fx
{
class Digital
{
public:
    explicit Digital (State& s) : on (s, params::digitalOn), type (s, params::digitalType), bits (s, params::digitalBits),
        crush (s, params::digitalCrush), rate (s, params::digitalRate), smooth (s, params::digitalSmooth), mix (s, params::digitalMix), jitter (s, params::digitalJitter), pre (s, params::digitalPre) {}

    void prepare (double sampleRate) { sr = sampleRate; amount.reset (sr, 0.03); reset(); }
    void reset() { held = {}; phase = { 1.0f, 1.0f }; z = {}; filtered = {}; low = {}; ring = 0.0f; }

    void process (Buffer& buffer, int n, float magnitude)
    {
        amount.setTargetValue (on.on() ? mix() * magnitude : 0.0f);
        if (! amount.isSmoothing() && amount.getTargetValue() <= 0.0f) return;

        const int kind = type.index();
        const float baseBits = std::array<float, 4> { 12.0f, 8.0f, 6.0f, 4.0f }[(size_t) juce::jlimit (0, 3, bits.index())];
        const float steps = std::pow (2.0f, juce::jmap (crush() * magnitude, baseBits, juce::jmax (2.5f, baseBits * 0.45f)) - 1.0f);
        float target = (float) sr * std::pow (2500.0f / (float) sr, rate() * magnitude); // same sound at any sample rate
        float levels = steps;
        if (kind == 3) { target = juce::jmin (target, 26040.0f) * 0.75f; levels = juce::jmin (steps, 2048.0f); }
        if (kind == 4) { target = juce::jmin (target * 1.5f, 40000.0f); levels = juce::jmin (steps, 2048.0f); }
        if (kind == 5) { target = juce::jmin (target, 16000.0f); levels = juce::jmin (steps, 8.0f); }
        if (kind == 6) target = juce::jmin (target, 8000.0f);
        const float ringStep = 30.0f * std::pow (60.0f, rate()) / (float) sr;
        const float inc = juce::jmin (1.0f, target / (float) sr);
        float cutoff = 20000.0f * std::pow (0.1f, smooth());
        if (kind == 6) cutoff = juce::jmin (cutoff, 3400.0f);
        if (kind == 2) cutoff = juce::jmin (cutoff, target * 0.45f);
        const float k = onePole (juce::jmin (cutoff, (float) sr * 0.45f), sr);
        const int channels = juce::jmin (2, buffer.getNumChannels());
        const float preK = onePole (juce::jmin (pre(), (float) sr * 0.45f), sr), shake = jitter() * 0.9f;
        const bool usePre = pre() < 19999.0f;

        for (int i = 0; i < n; ++i)
        {
            const float m = amount.getNextValue();
            ring += ringStep; if (ring >= 1.0f) ring -= 1.0f;
            for (int c = 0; c < channels; ++c)
            {
                const auto j = (size_t) c;
                const float x = buffer.getSample (c, i);
                phase[j] += inc * (1.0f + shake * (rng.nextFloat() * 2.0f - 1.0f));
                filtered[j] += preK * (x - filtered[j]);
                float source = usePre ? filtered[j] : x;
                if (kind == 3) source = std::tanh (source * 1.3f) / 1.15f; // sampler input stages
                if (kind == 4) source = std::tanh (source * 1.8f) / 1.5f;
                if (phase[j] >= 1.0f)
                {
                    phase[j] -= 1.0f;
                    held[j] = kind == 1 || kind == 7 ? source : std::round (source * levels) / levels;
                }
                z[j] += (kind == 8 ? 1.0f : k) * (held[j] - z[j]);
                float y = z[j];
                if (kind == 6) { low[j] += onePole (350.0f, sr) * (y - low[j]); y = std::tanh ((y - low[j]) * 3.0f) / 2.0f; } // telephone
                if (kind == 7) y *= std::sin (juce::MathConstants<float>::twoPi * ring) * 1.4f;                       // ring mod
                buffer.setSample (c, i, x + (y - x) * m);
            }
        }
    }

private:
    Param on, type, bits, crush, rate, smooth, mix, jitter, pre;
    juce::Random rng;
    std::array<float, 2> filtered {}, low {};
    float ring = 0.0f;
    juce::LinearSmoothedValue<float> amount;
    std::array<float, 2> held {}, phase {}, z {};
    double sr = 44100.0;
};
}
