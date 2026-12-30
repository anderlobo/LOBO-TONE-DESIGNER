#pragma once
#include "Common.h"

namespace fx
{
class Tremolo
{
public:
    explicit Tremolo (State& s) : on (s, params::treOn), mode (s, params::treMode), sync (s, params::treSync), div (s, params::treDiv),
        rate (s, params::treRate), depth (s, params::treDepth), shape (s, params::treShape), smooth (s, params::treSmooth),
        stereo (s, params::trePhase), pattern (s, params::trePattern), mix (s, params::treMix) {}

    void prepare (double sampleRate) { sr = sampleRate; amount.reset (sr, 0.03); reset(); }
    void reset() { phase = 0.0; gain = { 1.0f, 1.0f }; ap = {}; band = {}; }

    // ppq >= 0 while the DAW is playing: the pattern then locks to the bar.
    void process (Buffer& buffer, int n, float magnitude, double bpm, double ppq)
    {
        amount.setTargetValue (on.on() ? mix() * juce::jmin (1.0f, magnitude) : 0.0f);
        if (! amount.isSmoothing() && amount.getTargetValue() <= 0.0f) return;

        const double tempo = bpm > 0.0 ? bpm : 120.0;
        const double beats = std::array<double, 6> { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 }[(size_t) juce::jlimit (0, 5, div.index())];
        const int kind = mode.index(), form = shape.index(), channels = juce::jmin (2, buffer.getNumChannels());
        const double hz = sync.on() ? tempo / 60.0 / beats : (double) rate();
        const bool stepped = kind == 2 || kind == 7 || kind == 8;
        const double inc = (stepped ? hz / 16.0 : hz) / sr; // a gate cycle holds 16 steps
        if (sync.on() && ppq >= 0.0) phase = std::fmod (ppq / (beats * (stepped ? 16.0 : 1.0)), 1.0);

        static constexpr std::array<uint16_t, 14> patterns { 0x5555, 0xAAAA, 0xDDDD, 0xBBBB, 0x4949, 0x8989,
                                                            0x1111, 0x00FF, 0xEEEE, 0x6D6D, 0x5D17, 0xFF55, 0x1449, 0xF0AF }; // bit 0 = step 1
        const float k = 1.0f - std::exp (-1.0f / ((0.001f + smooth() * (stepped || kind == 5 ? 0.02f : 0.06f)) * (float) sr));
        const float lowK = onePole (800.0f, sr), d = depth(), twoPi = juce::MathConstants<float>::twoPi;

        for (int i = 0; i < n; ++i)
        {
            const float m = amount.getNextValue();
            for (int c = 0; c < channels; ++c)
            {
                const auto j = (size_t) c;
                float p = (float) phase + (c == 1 ? (kind == 3 ? 0.5f : stereo() / 360.0f) : 0.0f);
                p -= std::floor (p);
                float level; // 0..1
                if (kind == 8) // a new random level on every step
                {
                    const int step = juce::jlimit (0, 15, (int) (p * 16.0f));
                    level = 0.5f + 0.5f * std::sin ((float) (step * 37 + 11 + (int) pattern.index() * 53) * 1.7f);
                }
                else if (kind == 2 || kind == 7)
                {
                    const int step = juce::jlimit (0, 15, (int) (p * 16.0f));
                    const float inside = p * 16.0f - (float) step;
                    const bool hit = ((patterns[(size_t) pattern.index()] >> step) & 1) != 0;
                    level = hit && inside < 0.8f ? 1.0f : 0.0f;
                    if (kind == 7 && (step % 2) != c) level *= 0.15f; // hits bounce between sides
                }
                else if (kind == 5) level = p < 0.5f ? 1.0f : 0.0f;
                else if (kind == 6) level = std::pow (0.5f + 0.5f * std::sin (twoPi * p), 3.0f); // optical: slow dark, quick swell
                else if (form == 1) level = 1.0f - std::abs (2.0f * p - 1.0f);
                else if (form == 2) level = p < 0.5f ? 1.0f : 0.0f;
                else if (form == 3) level = 1.0f - p;
                else                level = 0.5f + 0.5f * std::sin (twoPi * p);
                gain[j] += k * (level - gain[j]);

                const float x = buffer.getSample (c, i);
                float y = x * (1.0f - d * (1.0f - gain[j]));
                if (kind == 1) // vibey: swept phase stages plus light volume movement
                {
                    const float corner = 200.0f * std::pow (10.0f, gain[j] * d);
                    const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (corner, (float) sr * 0.4f) / (float) sr);
                    const float a = (t - 1.0f) / (t + 1.0f);
                    float s = x;
                    for (auto& z : ap[j]) { const float out = a * s + z; z = s - a * out; s = out; }
                    y = 0.5f * (x + s) * (1.0f - 0.35f * d * (1.0f - gain[j]));
                }
                else if (kind == 4) // harmonic: lows and highs pulse in opposition
                {
                    band[j] += lowK * (x - band[j]);
                    y = band[j] * (1.0f - d * (1.0f - gain[j])) + (x - band[j]) * (1.0f - d * gain[j]);
                }
                buffer.setSample (c, i, x + (y - x) * m);
            }
            phase += inc; if (phase >= 1.0) phase -= 1.0;
        }
    }

private:
    Param on, mode, sync, div, rate, depth, shape, smooth, stereo, pattern, mix;
    juce::LinearSmoothedValue<float> amount;
    std::array<float, 2> gain { 1, 1 }, band {};
    std::array<std::array<float, 4>, 2> ap {};
    double sr = 44100.0, phase = 0.0;
};
}
