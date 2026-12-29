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
    void reset() { held = {}; phase = { 1.0f, 1.0f }; z = {}; filtered = {}; }

    void process (Buffer& buffer, int n, float magnitude)
    {
        amount.setTargetValue (on.on() ? mix() * magnitude : 0.0f);
        if (! amount.isSmoothing() && amount.getTargetValue() <= 0.0f) return;

        const int kind = type.index();
        const float baseBits = std::array<float, 4> { 12.0f, 8.0f, 6.0f, 4.0f }[(size_t) juce::jlimit (0, 3, bits.index())];
        const float steps = std::pow (2.0f, juce::jmap (crush() * magnitude, baseBits, juce::jmax (2.5f, baseBits * 0.45f)) - 1.0f);
        const float target = (float) sr * std::pow (2500.0f / (float) sr, rate() * magnitude); // same sound at any sample rate
        const float inc = target / (float) sr;
        float cutoff = 20000.0f * std::pow (0.1f, smooth());
        if (kind == 2) cutoff = juce::jmin (cutoff, target * 0.45f);
        const float k = onePole (juce::jmin (cutoff, (float) sr * 0.45f), sr);
        const int channels = juce::jmin (2, buffer.getNumChannels());
        const float preK = onePole (juce::jmin (pre(), (float) sr * 0.45f), sr), shake = jitter() * 0.9f;
        const bool usePre = pre() < 19999.0f;

        for (int i = 0; i < n; ++i)
        {
            const float m = amount.getNextValue();
            for (int c = 0; c < channels; ++c)
            {
                const auto j = (size_t) c;
                const float x = buffer.getSample (c, i);
                phase[j] += inc * (1.0f + shake * (rng.nextFloat() * 2.0f - 1.0f));
                filtered[j] += preK * (x - filtered[j]);
                const float source = usePre ? filtered[j] : x;
                if (phase[j] >= 1.0f)
                {
                    phase[j] -= 1.0f;
                    held[j] = kind == 1 ? source : std::round (source * steps) / steps;
                }
                z[j] += k * (held[j] - z[j]);
                buffer.setSample (c, i, x + (z[j] - x) * m);
            }
        }
    }

private:
    Param on, type, bits, crush, rate, smooth, mix, jitter, pre;
    juce::Random rng;
    std::array<float, 2> filtered {};
    juce::LinearSmoothedValue<float> amount;
    std::array<float, 2> held {}, phase {}, z {};
    double sr = 44100.0;
};
}
