#pragma once
#include "Common.h"

namespace fx
{
class Noise
{
public:
    explicit Noise (State& s) : on (s, params::noiseOn), type (s, params::noiseType), amount (s, params::noiseAmount),
        tone (s, params::noiseTone), mix (s, params::noiseMix), ducking (s, params::noiseDucking), width (s, params::noiseWidth),
        gate (s, params::noiseGate), lo (s, params::noiseLo), hi (s, params::noiseHi) {}

    void prepare (double sampleRate) { sr = sampleRate; gain.reset (sr, 0.05); reset(); }
    void reset() { ch = {}; envelope = 0.0f; hum = 0.0f; }

    // key = dry input, used for ducking.
    void process (Buffer& buffer, const Buffer& key, int n, float magnitude)
    {
        gain.setTargetValue (on.on() ? amount() * mix() * magnitude * 0.16f : 0.0f);
        if (! gain.isSmoothing() && gain.getTargetValue() <= 0.0f) return;

        const int kind = type.index(), channels = juce::jmin (2, buffer.getNumChannels());
        const float attack = onePole (30.0f, sr), release = onePole (4.0f, sr);
        const float crackleRate = (kind == 1 ? 28.0f : 7.0f) / (float) sr;
        const float popDecay = std::exp (-1.0f / (0.0007f * (float) sr));
        const float darkK = onePole (700.0f, sr), hissK = onePole (2500.0f, sr);
        for (auto& c : ch) c.tilt.set (tone(), sr);
        const float loK = onePole (lo(), sr), hiK = onePole (juce::jmin (hi(), (float) sr * 0.45f), sr);
        const bool useLo = lo() > 21.0f, useHi = hi() < 19999.0f, gated = gate.on();

        for (int i = 0; i < n; ++i)
        {
            float level = 0.0f;
            for (int c = 0; c < channels; ++c) level = juce::jmax (level, std::abs (key.getSample (c, i)));
            envelope += (level > envelope ? attack : release) * (level - envelope);
            float g = gain.getNextValue() * (1.0f - ducking() * juce::jlimit (0.0f, 1.0f, envelope * 4.0f));
            if (gated) g *= juce::jlimit (0.0f, 1.0f, (envelope - 0.002f) * 120.0f); // noise only while you play
            std::array<float, 2> add {};
            hum += 60.0f / (float) sr; if (hum >= 1.0f) hum -= 1.0f;
            slow += 0.125f / (float) sr; if (slow >= 1.0f) slow -= 1.0f;
            whistle += (900.0f + 500.0f * std::sin (juce::MathConstants<float>::twoPi * slow * 2.0f)) / (float) sr; if (whistle >= 1.0f) whistle -= 1.0f;

            for (int c = 0; c < channels; ++c)
            {
                auto& s = ch[(size_t) c];
                const float white = rng.nextFloat() * 2.0f - 1.0f;
                const float pink = s.pink (white);
                s.dark += darkK * (pink - s.dark);
                s.hiss += hissK * (white - s.hiss);
                const float high = white - s.hiss;
                float x = 0.0f;

                if (kind <= 1) // vinyl: surface noise, crackle and rumble
                {
                    s.pop *= popDecay;
                    if (rng.nextFloat() < crackleRate)
                        s.pop = (rng.nextBool() ? 1.0f : -1.0f) * std::pow (rng.nextFloat(), 3.0f) * 7.0f;
                    x = pink * 0.35f + s.pop * (0.4f + 0.6f * std::abs (white)) + s.dark * 0.8f;
                }
                else if (kind == 2) x = pink * 0.6f + high * 0.25f;
                else if (kind == 3) x = pink * 0.4f + high * 0.45f;
                else if (kind == 4) x = high * 0.35f + pink * 0.5f + 0.25f * std::sin (juce::MathConstants<float>::twoPi * hum);
                else if (kind == 5) x = s.dark * 2.5f;
                else if (kind == 6) // rain
                {
                    s.pop *= 0.92f;
                    if (rng.nextFloat() < 1500.0f / (float) sr) s.pop = (rng.nextFloat() - 0.5f) * 2.5f * rng.nextFloat();
                    x = s.pop * 0.7f + high * 0.2f;
                }
                else if (kind == 7) x = (pink - s.dark) * 1.4f + 0.12f * std::sin (juce::MathConstants<float>::twoPi * whistle);
                else if (kind == 8) { const float a = juce::MathConstants<float>::twoPi * hum; x = 0.5f * std::sin (a) + 0.3f * std::sin (2 * a) + 0.2f * std::sin (3 * a); }
                else if (kind == 9) x = high * (std::sin (juce::MathConstants<float>::twoPi * slow * 13.0f) * std::sin (juce::MathConstants<float>::twoPi * slow * 29.0f) > 0.2f ? 1.0f : 0.1f);
                else if (kind == 10) x = high * 0.2f + (std::fmod (slow * 192.0f, 1.0f) < 0.06f ? white * 0.9f : 0.0f);
                else if (kind == 11) x = s.dark * 3.5f * (0.6f + 0.4f * std::sin (juce::MathConstants<float>::twoPi * (slow + 0.3f * (float) c)));
                else if (kind == 12) { const float w = 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * slow); x = (pink * 0.8f + s.dark) * (0.15f + w * w); }
                else                x = high * 0.5f;

                float out = s.tilt (x);
                if (useLo) { s.low += loK * (out - s.low); out -= s.low; }
                if (useHi) { s.high += hiK * (out - s.high); out = s.high; }
                add[(size_t) c] = out * g;
            }
            const float mid = 0.5f * (add[0] + add[1]), w = width();
            for (int c = 0; c < channels; ++c)
                buffer.addSample (c, i, channels == 2 ? mid + (add[(size_t) c] - mid) * w : add[0]);
        }
    }

private:
    struct Channel
    {
        float b0 = 0, b1 = 0, b2 = 0, dark = 0, hiss = 0, pop = 0, low = 0, high = 0;
        Tilt tilt;
        float pink (float w) // Paul Kellet, economy version
        {
            b0 = 0.99765f * b0 + w * 0.0990460f;
            b1 = 0.96300f * b1 + w * 0.2965164f;
            b2 = 0.57000f * b2 + w * 1.0526913f;
            return (b0 + b1 + b2 + w * 0.1848f) * 0.22f;
        }
    };
    Param on, type, amount, tone, mix, ducking, width, gate, lo, hi;
    std::array<Channel, 2> ch;
    juce::Random rng;
    juce::LinearSmoothedValue<float> gain;
    double sr = 44100.0;
    float envelope = 0.0f, hum = 0.0f, slow = 0.0f, whistle = 0.0f;
};
}
