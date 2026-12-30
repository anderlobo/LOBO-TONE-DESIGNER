#pragma once
#include "Common.h"

namespace fx
{
class Chorus
{
public:
    explicit Chorus (State& s) : on (s, params::choOn), mode (s, params::choMode), sync (s, params::choSync), div (s, params::choDiv),
        rate (s, params::choRate), depth (s, params::choDepth), delayMs (s, params::choDelay), feedback (s, params::choFeedback),
        width (s, params::choWidth), tone (s, params::choTone), mix (s, params::choMix) {}

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& l : lines) l.assign ((size_t) (sr * 0.06), 0.0f);
        amount.reset (sr, 0.03);
        reset();
    }
    void reset() { for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f); pos = 0; phase = slow = 0.0f; low = last = {}; dirty = false; }

    void process (Buffer& buffer, int n, float magnitude, double bpm)
    {
        amount.setTargetValue (on.on() ? mix() * juce::jmin (1.0f, magnitude) : 0.0f);
        if (! amount.isSmoothing() && amount.getTargetValue() <= 0.0f) { if (dirty) reset(); return; }
        dirty = true;

        float hz = rate();
        if (sync.on())
            hz = (float) (bpm > 0.0 ? bpm : 120.0) / 60.0f / std::array<float, 6> { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f }[(size_t) juce::jlimit (0, 5, div.index())];
        const int kind = mode.index(), channels = juce::jmin (2, buffer.getNumChannels()), size = (int) lines[0].size();
        const int voices = kind == 1 ? 3 : (kind == 0 || kind == 8 ? 2 : 1);
        const bool flanger = kind == 4 || kind == 5, juno = kind == 6 || kind == 7;
        if (kind == 5) hz *= 0.3f;
        if (kind == 7) hz *= 1.7f;
        if (kind == 8) hz *= 0.12f;
        const float centre = (flanger ? 0.15f : (juno ? 0.3f : 1.0f)) * delayMs() * 0.001f * (float) sr;
        const float range = flanger ? 0.0017f : (juno ? 0.0022f : (kind == 8 ? 0.0015f : 0.004f));
        const float swing = juce::jmin (centre - 2.0f, depth() * (float) sr * (kind == 3 ? juce::jmin (0.004f, 0.02f / hz) : range));
        const float regen = kind == 4 ? juce::jmax (0.6f, feedback()) : (kind == 5 ? juce::jmax (0.85f, feedback()) : feedback());
        const float k = onePole (juce::jmin (tone(), (float) sr * 0.45f), sr), twoPi = juce::MathConstants<float>::twoPi;

        for (int i = 0; i < n; ++i)
        {
            phase += hz / (float) sr; if (phase >= 1.0f) phase -= 1.0f;
            slow += hz * 0.31f / (float) sr; if (slow >= 1.0f) slow -= 1.0f;
            std::array<float, 2> x {}, wet {};

            for (int c = 0; c < channels; ++c)
            {
                const auto j = (size_t) c;
                x[j] = buffer.getSample (c, i);
                lines[j][(size_t) pos] = x[j] * (flanger ? 1.0f - 0.4f * regen : 1.0f) + last[j] * regen;
                float sum = 0.0f;
                for (int v = 0; v < voices; ++v)
                {
                    const float offset = (float) v / (float) voices + (c == 1 ? (kind == 2 || juno || kind == 8 ? 0.5f : 0.25f) : 0.0f);
                    float lfo = std::sin (twoPi * (phase + offset));
                    if (juno) lfo = 4.0f * std::abs (std::fmod (phase + offset, 1.0f) - 0.5f) - 1.0f; // triangle
                    if (kind == 1) lfo = 0.7f * lfo + 0.3f * std::sin (twoPi * (slow + offset));
                    float r = (float) pos - juce::jlimit (1.0f, (float) (size - 2), centre * (1.0f + 0.15f * (float) v) + swing * lfo);
                    if (r < 0.0f) r += (float) size;
                    const int a = (int) r;
                    const float f = r - (float) a;
                    sum += lines[j][(size_t) (a % size)] * (1.0f - f) + lines[j][(size_t) ((a + 1) % size)] * f;
                }
                sum /= std::sqrt ((float) voices);
                low[j] += k * (sum - low[j]);
                wet[j] = low[j];
                last[j] = std::tanh (low[j]);
            }
            pos = (pos + 1) % size;

            if (channels == 2)
            {
                const float mid = 0.5f * (wet[0] + wet[1]), side = 0.5f * (wet[0] - wet[1]) * width();
                wet = { mid + side, mid - side };
            }
            const float m = amount.getNextValue();
            for (int c = 0; c < channels; ++c)
            {
                const auto j = (size_t) c;
                const float dryGain = kind == 3 ? 1.0f - m : 1.0f - 0.35f * m;
                buffer.setSample (c, i, x[j] * dryGain + wet[j] * m * (kind == 3 ? 1.0f : 0.8f));
            }
        }
    }

private:
    Param on, mode, sync, div, rate, depth, delayMs, feedback, width, tone, mix;
    std::array<std::vector<float>, 2> lines;
    juce::LinearSmoothedValue<float> amount;
    std::array<float, 2> low {}, last {};
    double sr = 44100.0;
    float phase = 0, slow = 0;
    int pos = 0;
    bool dirty = false;
};
}
