#pragma once
#include "Common.h"

namespace fx
{
// Records the input and plays each previous segment back (reversed, stretched or repeated).
class Reverse
{
public:
    explicit Reverse (State& s) : on (s, params::revOn), mode (s, params::revMode), sync (s, params::revSync), div (s, params::revDiv),
        time (s, params::revTime), mix (s, params::revMix), feedback (s, params::revFeedback), fade (s, params::revFade),
        tone (s, params::revTone), chance (s, params::revChance), width (s, params::revWidth) {}

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& l : lines) l.assign ((size_t) (sr * 26.0), 0.0f);
        amount.reset (sr, 0.03);
        reset();
    }
    void reset()
    {
        if (dirty) for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        pos = step = segment = 0; low = {}; dirty = false; play = true; scatter = 0.0f;
    }

    void process (Buffer& buffer, int n, float magnitude, double bpm)
    {
        amount.setTargetValue (on.on() ? mix() * juce::jmin (1.0f, magnitude) : 0.0f);
        if (! amount.isSmoothing() && amount.getTargetValue() <= 0.0f) { if (dirty) reset(); return; }
        dirty = true;

        const std::array<float, 6> beats { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f };
        const float seconds = sync.on() ? beats[(size_t) juce::jlimit (0, 5, div.index())] * 60.0f / (float) (bpm > 0.0 ? bpm : 120.0)
                                        : time() * 0.001f;
        const int size = (int) lines[0].size();
        const int wanted = juce::jlimit (256, size / 4, (int) (seconds * sr));
        const int chosen = mode.index(), channels = juce::jmin (2, buffer.getNumChannels());
        const float k = onePole (juce::jmin (tone(), (float) sr * 0.45f), sr);

        for (int i = 0; i < n; ++i)
        {
            if (step >= segment) // new segment: keep its length until it ends
            {
                segment = wanted; step = 0;
                play = rng.nextFloat() <= chance();
                scatter = rng.nextFloat();
                pick = rng.nextInt (6);
            }
            const int kind = chosen == 9 ? pick : chosen; // Glitch changes mode on every segment
            const float m = amount.getNextValue();
            const float edge = juce::jmax (32.0f, fade() * 0.5f * (float) segment);
            float window = juce::jlimit (0.0f, 1.0f, juce::jmin ((float) step, (float) (segment - step)) / edge);
            if (kind == 1) window *= std::pow ((float) step / (float) segment, 2.0f); // swell

            for (int c = 0; c < channels; ++c)
            {
                const auto j = (size_t) c;
                const float x = buffer.getSample (c, i);
                const float spread = (c == 1 ? width() * 0.25f * (float) segment : 0.0f);
                auto read = [this, j, size] (float delay)
                {
                    float r = (float) pos - juce::jlimit (1.0f, (float) (size - 2), delay);
                    if (r < 0.0f) r += (float) size;
                    const int a = (int) r;
                    const float f = r - (float) a;
                    return lines[j][(size_t) (a % size)] * (1.0f - f) + lines[j][(size_t) ((a + 1) % size)] * f;
                };

                float y;
                if (kind == 2)      y = read (spread + 1.0f + 3.0f * (float) (step % juce::jmax (1, segment / 2)));
                else if (kind == 3) y = read (spread + (float) segment + 0.5f * (float) step); // previous segment, forwards
                else if (kind == 4) y = read (spread + (float) segment + (float) (juce::jmax (1, segment / 4) * (step / juce::jmax (1, segment / 4))));
                else if (kind == 5) y = read (spread + 1.0f + 2.0f * (float) step) * 0.7f
                                      + read (spread + 1.0f + 2.0f * (float) ((step + segment / 3) % segment) + scatter * (float) segment * 0.5f) * 0.6f;
                else if (kind == 6) { const float u = (float) step / (float) segment; y = read (spread + 1.0f + (float) segment * (u + 2.5f * u * u)); } // backspin
                else if (kind == 7) { const float u = (float) step / (float) segment; y = read (spread + 1.0f + 0.5f * u * u * (float) segment); }       // tape stop
                else if (kind == 8) y = read (spread + (float) segment - (float) (step % juce::jmax (1, segment / 2)) * 1.0f + 1.0f);                  // double time
                else                y = read (spread + 1.0f + 2.0f * (float) step);

                float w = play ? y * window : 0.0f;
                low[j] += k * (w - low[j]);
                w = low[j];
                lines[j][(size_t) pos] = std::tanh (x + w * feedback());
                const float wet = play ? w : x;
                buffer.setSample (c, i, x + (wet - x) * m);
            }
            pos = (pos + 1) % size;
            ++step;
        }
    }

private:
    Param on, mode, sync, div, time, mix, feedback, fade, tone, chance, width;
    std::array<std::vector<float>, 2> lines;
    juce::LinearSmoothedValue<float> amount;
    juce::Random rng;
    std::array<float, 2> low {};
    double sr = 44100.0;
    float scatter = 0.0f;
    int pos = 0, step = 0, segment = 0, pick = 0;
    bool dirty = false, play = true;
};
}
