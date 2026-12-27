#pragma once
#include <juce_dsp/juce_dsp.h>
#include "../Parameters.h"

namespace fx
{
using State = juce::AudioProcessorValueTreeState;
using Buffer = juce::AudioBuffer<float>;
using Delay = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None>;

struct Param
{
    Param (State& s, const char* id) : v (s.getRawParameterValue (id)) { jassert (v != nullptr); }
    float operator()() const { return v->load(); }
    bool on() const          { return v->load() > 0.5f; }
    int index() const        { return (int) v->load(); }
    std::atomic<float>* v;
};

inline float onePole (float hz, double sr) { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sr); }

// Tilt EQ: t = 0 dark, 0.5 flat, 1 bright (about +/-6 dB).
struct Tilt
{
    float z = 0.0f, k = 0.0f, lo = 1.0f, hi = 1.0f;
    void set (float t, double sr)
    {
        k = onePole (1500.0f, sr);
        hi = juce::Decibels::decibelsToGain ((t - 0.5f) * 12.0f);
        lo = 1.0f / hi;
    }
    float operator() (float x) { z += k * (x - z); return z * lo + (x - z) * hi; }
};

struct DcBlock
{
    float x1 = 0.0f, y1 = 0.0f;
    float operator() (float x, float r) { y1 = x - x1 + r * y1; x1 = x; return y1; }
};
}
