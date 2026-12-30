#pragma once
#include "Common.h"

namespace fx
{
// 8-line feedback delay network with input diffusion and high-frequency damping.
class Space
{
public:
    explicit Space (State& s) : on (s, params::spaceOn), type (s, params::spaceType), size (s, params::spaceSize),
        decay (s, params::spaceDecay), mix (s, params::spaceMix), lowCut (s, params::spaceLo), highCut (s, params::spaceHi), pre (s, params::spacePre), tone (s, params::spaceTone),
        damping (s, params::spaceDamp), mod (s, params::spaceMod), vintage (s, params::spaceVintage), width (s, params::spaceWidth), duck (s, params::spaceDuck) {}

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sr = spec.sampleRate;
        for (auto& l : lines) l.assign ((size_t) (0.45 * sr), 0.0f);
        for (auto& p : predelay) p.assign ((size_t) (0.26 * sr) + 4, 0.0f);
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
        for (auto& p : predelay) std::fill (p.begin(), p.end(), 0.0f);
        tilt = {}; envelope = lfo = gateGain = 0.0f; hold = 0; prePos = 0;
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

        const auto t = (size_t) juce::jlimit (0, 14, type.index());
        const float scale = std::array<float, 15> { 0.6f, 0.4f, 1.15f, 0.75f, 0.6f, 1.45f, 1.9f, 1.6f, 0.8f, 0.25f, 1.3f, 2.0f, 0.5f, 0.9f, 0.7f }[t] * juce::jmap (size(), 0.6f, 1.6f) / 1.15f;
        const float rt60 = 0.25f * std::pow (24.0f, decay()) * std::array<float, 15> { 1.0f, 0.8f, 1.4f, 1.0f, 1.0f, 1.7f, 2.4f, 3.0f, 1.2f, 0.7f, 2.0f, 1.8f, 0.6f, 1.6f, 1.1f }[t];
        const float dampK = onePole (juce::jmin ((float) sr * 0.45f, std::array<float, 15> { 10000.0f, 5500.0f, 6500.0f, 3200.0f, 6000.0f, 5500.0f, 4500.0f, 9000.0f, 8000.0f, 9000.0f, 2500.0f, 4000.0f, 7000.0f, 8000.0f, 12000.0f }[t]
                                                        * std::pow (4.0f, 0.5f - damping())), sr);
        const float apG = t == 3 ? 0.75f : 0.6f;
        const float age = vintage() * magnitude, steps = std::pow (2.0f, 15.0f - 7.0f * age);
        const float preSamples = pre() * 0.001f * (float) sr, depth = mod() * 0.0012f * (float) sr;
        for (auto& x : tilt) x.set (tone(), sr);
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
                auto& line = predelay[(size_t) c];
                const int plen = (int) line.size();
                line[(size_t) prePos] = buffer.getSample (src, s);
                const float delayed = line[(size_t) ((prePos - (int) preSamples + plen) % plen)];
                float x = lp.processSample (c, hp.processSample (c, delayed));
                if (age > 0.0f) x = std::round (std::tanh (x * (1.0f + 2.0f * age)) / (1.0f + 2.0f * age) * steps) / steps;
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

            prePos = (prePos + 1) % (int) predelay[0].size();
            lfo += 0.6f / (float) sr; if (lfo >= 1.0f) lfo -= 1.0f;
            std::array<float, 8> y {};
            for (size_t i = 0; i < 8; ++i)
            {
                length[i] += 0.0005f * (target[i] - length[i]);
                float read = (float) pos - juce::jmin (length[i] + depth * (1.0f + std::sin (juce::MathConstants<float>::twoPi * (lfo + (float) i * 0.125f))), (float) (sizeL - 4));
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
            std::array<float, 2> out { (y[0] - y[2] + y[4] - y[6]) * 0.8f, (y[1] - y[3] + y[5] - y[7]) * 0.8f };
            const float level = std::abs (buffer.getSample (0, s));
            envelope += (level > envelope ? 0.01f : 0.0002f) * (level - envelope);
            float ducked = 1.0f - duck() * juce::jlimit (0.0f, 1.0f, envelope * 5.0f);
            if (t == 13) // gated: the tail is cut shortly after the note
            {
                if (level > 0.02f) hold = (int) (sr * 0.18);
                if (hold > 0) --hold;
                gateGain += 0.004f * ((hold > 0 ? 1.0f : 0.0f) - gateGain);
                ducked *= gateGain;
            }
            for (size_t c = 0; c < 2; ++c) out[c] = tilt[c] (out[c]) * ducked;
            const float mid = 0.5f * (out[0] + out[1]), side = 0.5f * (out[0] - out[1]) * width();
            out = { mid + side, mid - side };
            for (int c = 0; c < channels; ++c)
                buffer.setSample (c, s, buffer.getSample (c, s) * (1.0f - 0.4f * m) + out[(size_t) c] * m);
        }
    }

private:
    Param on, type, size, decay, mix, lowCut, highCut, pre, tone, damping, mod, vintage, width, duck;
    std::array<std::vector<float>, 2> predelay;
    std::array<Tilt, 2> tilt;
    float envelope = 0, lfo = 0, gateGain = 0;
    int prePos = 0, hold = 0;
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
