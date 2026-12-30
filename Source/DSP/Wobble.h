#pragma once
#include "Common.h"

namespace fx
{
// Tape wow & flutter. The delay is always 100 % wet around a fixed centre that is
// reported to the DAW as latency, so there is no comb filtering against the dry signal.
class Wobble
{
public:
    explicit Wobble (State& s) : on (s, params::wobbleOn), type (s, params::wobbleType), amount (s, params::wobbleAmount),
        depth (s, params::wobbleDepth), rate (s, params::wobbleRate), sync (s, params::wobbleSync), stereo (s, params::wobbleStereo), drifting (s, params::wobbleDrift), flutterRate (s, params::wobbleFlutterRate) {}

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        centre = (int) std::round (0.012 * sr);
        for (auto& b : buffers) b.assign ((size_t) (centre * 2 + 8), 0.0f);
        wowAmt.reset (sr, 0.1); flutterAmt.reset (sr, 0.1);
        reset();
    }
    void reset() { for (auto& b : buffers) std::fill (b.begin(), b.end(), 0.0f); pos = 0; wow = flutter = drift = driftTarget = jitter = jitterTarget = 0.0f; counter = 0; }
    int latency() const { return centre; }

    void process (Buffer& buffer, int n, float magnitude, double bpm)
    {
        float hz = rate();
        if (sync.on() && bpm > 0.0) // nearest musical division: 1 bar ... 1/16
        {
            float best = 0.0f;
            for (float cyclesPerBeat : { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f })
            {
                const float f = (float) bpm / 60.0f * cyclesPerBeat;
                if (best == 0.0f || std::abs (std::log (f / rate())) < std::abs (std::log (best / rate()))) best = f;
            }
            hz = best;
        }

        const int kind = juce::jlimit (0, 7, type.index());
        const std::array<float, 8> wowScale { 1.0f, 1.0f, 0.0f, 1.5f, 1.2f, 0.7f, 1.6f, 2.0f }, flutterScale { 1.0f, 0.0f, 1.0f, 0.3f, 2.5f, 0.0f, 0.0f, 0.0f };
        const std::array<float, 8> speed { 1.0f, 1.0f, 1.0f, 0.9f, 1.0f, 8.0f, 0.5f, 0.3f };
        hz *= speed[(size_t) kind];
        const float chaos = kind == 4 ? 0.8f : (kind == 6 ? 1.0f : drifting());
        const float d = on.on() ? amount() * depth() * magnitude : 0.0f;
        // Constant peak pitch deviation (about 2.5 %) whatever the rate.
        wowAmt.setTargetValue (wowScale[(size_t) kind] * d * (float) sr * juce::jmin (0.009f, 0.025f / (juce::MathConstants<float>::twoPi * hz)));
        flutterAmt.setTargetValue (flutterScale[(size_t) kind] * d * (float) sr * 0.00022f);

        const int channels = juce::jmin (2, buffer.getNumChannels()), size = (int) buffers[0].size();
        const float k = onePole (3.0f, sr), jk = onePole (25.0f, sr), twoPi = juce::MathConstants<float>::twoPi;

        for (int i = 0; i < n; ++i)
        {
            if (--counter <= 0)
            {
                counter = (int) (sr * 0.05);
                driftTarget = rng.nextFloat() * 2.0f - 1.0f;
                jitterTarget = rng.nextFloat() * 2.0f - 1.0f;
            }
            drift += k * (driftTarget - drift);
            jitter += jk * (jitterTarget - jitter);
            wow += hz / (float) sr;       if (wow >= 1.0f) wow -= 1.0f;
            flutter += flutterRate() / (float) sr; if (flutter >= 1.0f) flutter -= 1.0f;
            const float wa = wowAmt.getNextValue(), fa = flutterAmt.getNextValue();

            for (int c = 0; c < channels; ++c)
            {
                const float offset = (c == 1 && stereo.on()) ? 0.25f : 0.0f;
                const float mod = wa * ((1.0f - 0.6f * chaos) * std::sin (twoPi * (wow + offset)) + 0.6f * chaos * drift)
                                + fa * (0.7f * std::sin (twoPi * (flutter + offset)) + 0.5f * jitter);
                auto& line = buffers[(size_t) c];
                line[(size_t) pos] = buffer.getSample (c, i);

                float read = (float) pos - juce::jlimit (2.0f, (float) (centre * 2), (float) centre + mod);
                if (read < 0.0f) read += (float) size;
                const int i1 = (int) read;
                const float t = read - (float) i1;
                const float y0 = line[(size_t) ((i1 + size - 1) % size)], y1 = line[(size_t) (i1 % size)],
                            y2 = line[(size_t) ((i1 + 1) % size)],        y3 = line[(size_t) ((i1 + 2) % size)];
                const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                buffer.setSample (c, i, ((c3 * t + c2) * t + c1) * t + y1);
            }
            pos = (pos + 1) % size;
        }
    }

private:
    Param on, type, amount, depth, rate, sync, stereo, drifting, flutterRate;
    std::array<std::vector<float>, 2> buffers;
    juce::LinearSmoothedValue<float> wowAmt, flutterAmt;
    juce::Random rng;
    double sr = 44100.0;
    int centre = 529, pos = 0, counter = 0;
    float wow = 0, flutter = 0, drift = 0, driftTarget = 0, jitter = 0, jitterTarget = 0;
};
}
