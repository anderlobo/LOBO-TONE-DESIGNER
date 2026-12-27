#pragma once
#include "Common.h"

namespace fx
{
// 8-line feedback delay network with input diffusion and high-frequency damping.
class Space
{
public:
    explicit Space (State& s) : on (s, params::spaceOn), type (s, params::spaceType), size (s, params::spaceSize),
        decay (s, params::spaceDecay), mix (s, params::spaceMix), lowCut (s, params::spaceLo), highCut (s, params::spaceHi) {}

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sr = spec.sampleRate;
        for (auto& l : lines) l.assign ((size_t) (0.16 * sr), 0.0f);
        for (size_t a = 0; a < 4; ++a)
            diffusers[a].assign ((size_t) (sr * std::array<double, 4> { 0.0047, 0.0051, 0.0017, 0.0019 }[a]), 0.0f);
        hp.prepare (spec); hp.setType (juce::dsp::StateVariableTPTFilterType::highpass);
        lp.prepare (spec); lp.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        amount.reset (sr, 0.05);
        reset();
    }
    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& d : diffusers) std::fill (d.begin(), d.end(), 0.0f);
        damp = {}; length = {}; apPos = {}; pos = 0; hp.reset(); lp.reset();
    }

    void process (Buffer& buffer, int n, float magnitude)
    {
        amount.setTargetValue (on.on() ? mix() * magnitude : 0.0f);
        if (! amount.isSmoothing() && amount.getTargetValue() <= 0.0f)
        {
            if (active) { reset(); active = false; }
            return;
        }
        active = true;

        const auto t = (size_t) juce::jlimit (0, 3, type.index());
        const float scale = std::array<float, 4> { 0.6f, 0.4f, 1.15f, 0.75f }[t] * juce::jmap (size(), 0.6f, 1.6f) / 1.15f;
        const float rt60 = 0.25f * std::pow (24.0f, decay()) * (t == 2 ? 1.4f : 1.0f);
        const float dampK = onePole (std::array<float, 4> { 10000.0f, 5500.0f, 6500.0f, 3200.0f }[t], sr);
        const float apG = t == 3 ? 0.75f : 0.6f;
        const std::array<float, 8> ms { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.3f, 67.7f, 73.1f };

        std::array<float, 8> target {}, gain {};
        for (size_t i = 0; i < 8; ++i)
        {
            target[i] = ms[i] * 0.001f * (float) sr * scale * 1.35f;
            if (length[i] <= 0.0f) length[i] = target[i];
            gain[i] = std::pow (10.0f, -3.0f * target[i] / (rt60 * (float) sr));
        }
        hp.setCutoffFrequency (juce::jmin (lowCut(), (float) sr * 0.45f));
        lp.setCutoffFrequency (juce::jmin (highCut(), (float) sr * 0.45f));

        const int channels = juce::jmin (2, buffer.getNumChannels()), sizeL = (int) lines[0].size();

        for (int s = 0; s < n; ++s)
        {
            std::array<float, 2> in {};
            for (int c = 0; c < 2; ++c)
            {
                const int src = juce::jmin (c, channels - 1);
                float x = lp.processSample (c, hp.processSample (c, buffer.getSample (src, s)));
                for (int a = c; a < 4; a += 2)
                {
                    auto& d = diffusers[(size_t) a];
                    auto& p = apPos[(size_t) a];
                    const float y = d[(size_t) p], v = x + y * apG;
                    d[(size_t) p] = v;
                    x = y - v * apG;
                    if (++p >= (int) d.size()) p = 0;
                }
                in[(size_t) c] = x;
            }

            std::array<float, 8> y {};
            for (size_t i = 0; i < 8; ++i)
            {
                length[i] += 0.0005f * (target[i] - length[i]);
                float read = (float) pos - juce::jmin (length[i], (float) (sizeL - 4));
                if (read < 0.0f) read += (float) sizeL;
                const int a = (int) read;
                const float f = read - (float) a;
                const float v = lines[i][(size_t) (a % sizeL)] * (1.0f - f) + lines[i][(size_t) ((a + 1) % sizeL)] * f;
                damp[i] += dampK * (v - damp[i]);
                y[i] = damp[i] * gain[i];
            }

            auto h = y; // fast Hadamard mixing matrix
            for (size_t step = 1; step < 8; step *= 2)
                for (size_t i = 0; i < 8; i += step * 2)
                    for (size_t j = i; j < i + step; ++j)
                    {
                        const float a = h[j], b = h[j + step];
                        h[j] = a + b; h[j + step] = a - b;
                    }
            for (size_t i = 0; i < 8; ++i) lines[i][(size_t) pos] = in[i % 2] * 0.5f + h[i] * 0.35355339f;
            pos = (pos + 1) % sizeL;

            const float m = amount.getNextValue();
            const std::array<float, 2> out { (y[0] - y[2] + y[4] - y[6]) * 0.8f, (y[1] - y[3] + y[5] - y[7]) * 0.8f };
            for (int c = 0; c < channels; ++c)
                buffer.setSample (c, s, buffer.getSample (c, s) * (1.0f - 0.4f * m) + out[(size_t) c] * m);
        }
    }

private:
    Param on, type, size, decay, mix, lowCut, highCut;
    std::array<std::vector<float>, 8> lines;
    std::array<std::vector<float>, 4> diffusers;
    std::array<int, 4> apPos {};
    std::array<float, 8> damp {}, length {};
    juce::dsp::StateVariableTPTFilter<float> hp, lp;
    juce::LinearSmoothedValue<float> amount;
    double sr = 44100.0;
    int pos = 0;
    bool active = false;
};
}
