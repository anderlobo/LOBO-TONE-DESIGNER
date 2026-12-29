#pragma once
#include "Common.h"

namespace fx
{
// Monotonic waveshapers (no fold-over), loudness compensated, with a constant
// latency for every oversampling setting.
class Distort
{
public:
    explicit Distort (State& s) : on (s, params::distortOn), type (s, params::distortType), drive (s, params::distortDrive),
        tone (s, params::distortTone), mix (s, params::distortMix), lo (s, params::distortLo), hi (s, params::distortHi),
        oversample (s, params::oversample), hq (s, params::hq), bias (s, params::distortBias), dynamics (s, params::distortDyn) {}

    static float shape (float x, int kind)
    {
        switch (kind)
        {
            case 0:  return std::tanh (x + 0.25f) - 0.244919f;                        // Tube
            case 1:  return x / std::pow (1.0f + std::pow (std::abs (x), 2.5f), 0.4f); // Tape
            case 2:  return x >= 0.0f ? std::tanh (x) : std::tanh (0.7f * x) / 0.7f;   // Preamp
            default: return std::tanh (4.0f * (x + 0.12f)) - 0.446244f;                // Fuzz
        }
    }

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sr = spec.sampleRate;
        using OS = juce::dsp::Oversampling<float>;
        os2 = std::make_unique<OS> (spec.numChannels, 1, OS::filterHalfBandPolyphaseIIR, true, true);
        os4 = std::make_unique<OS> (spec.numChannels, 2, OS::filterHalfBandPolyphaseIIR, true, true);
        os2->initProcessing (spec.maximumBlockSize);
        os4->initProcessing (spec.maximumBlockSize);
        maxLatency = (int) std::round (juce::jmax (os2->getLatencyInSamples(), os4->getLatencyInSamples()));

        for (auto* d : { &dryDelay, &restDelay, &padDelay }) { d->setMaximumDelayInSamples (maxLatency + 4); d->prepare (spec); }
        hp.prepare (spec); hp.setType (juce::dsp::StateVariableTPTFilterType::highpass);
        lp.prepare (spec); lp.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        wet.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize);
        rest.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize);
        amountSmooth.reset (sr, 0.03); gainSmooth.reset (sr, 0.03);
        reset();
    }
    void reset()
    {
        os2->reset(); os4->reset(); dryDelay.reset(); restDelay.reset(); padDelay.reset(); hp.reset(); lp.reset();
        tilt = {}; dc = {}; follower = 0.0f;
    }
    int latency() const { return maxLatency; }

    void process (Buffer& buffer, int n, float magnitude)
    {
        const int channels = juce::jmin (2, buffer.getNumChannels()), kind = type.index();
        const int mode = oversample.on() ? (hq.on() ? 2 : 1) : 0;
        const int osLatency = mode == 0 ? 0 : (int) std::round ((mode == 1 ? *os2 : *os4).getLatencyInSamples());

        amountSmooth.setTargetValue (on.on() ? mix() * juce::jmin (1.0f, magnitude * 4.0f) : 0.0f);
        gainSmooth.setTargetValue (juce::Decibels::decibelsToGain (drive() * magnitude * 30.0f));
        hp.setCutoffFrequency (juce::jmin (lo(), (float) sr * 0.45f));
        lp.setCutoffFrequency (juce::jmin (hi(), (float) sr * 0.45f));
        const bool focused = lo() > 21.0f || hi() < 19999.0f;

        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float x = buffer.getSample (c, i);
                const float band = focused ? lp.processSample (c, hp.processSample (c, x)) : x;
                wet.setSample (c, i, band);
                rest.setSample (c, i, x - band);
            }

        // Dynamics: loud notes push the drive harder.
        const float level = wet.getRMSLevel (0, 0, n);
        follower += (level > follower ? 0.4f : 0.05f) * (level - follower);
        const float g = gainSmooth.skip (n) * (1.0f + dynamics() * juce::jmin (follower * 8.0f, 3.0f) * magnitude);
        const float offset = bias() * 0.6f * magnitude; // even harmonics
        const float ref = 0.2f;
        const float makeup = ref * 2.0f / (shape (ref * g + offset, kind) - shape (-ref * g + offset, kind));

        juce::dsp::AudioBlock<float> block (wet.getArrayOfWritePointers(), (size_t) channels, (size_t) n);
        auto apply = [g, makeup, kind, offset] (juce::dsp::AudioBlock<float> b)
        {
            for (size_t c = 0; c < b.getNumChannels(); ++c)
                for (size_t i = 0; i < b.getNumSamples(); ++i)
                    b.getChannelPointer (c)[i] = (shape (b.getChannelPointer (c)[i] * g + offset, kind) - shape (offset, kind)) * makeup;
        };
        if (mode == 0) apply (block);
        else
        {
            auto& os = mode == 1 ? *os2 : *os4;
            apply (os.processSamplesUp (block));
            os.processSamplesDown (block);
        }

        for (int c = 0; c < channels; ++c) tilt[(size_t) c].set (tone(), sr);
        const float r = 1.0f - juce::MathConstants<float>::twoPi * 10.0f / (float) sr;

        for (int i = 0; i < n; ++i)
        {
            const float m = amountSmooth.getNextValue();
            for (int c = 0; c < channels; ++c)
            {
                const auto k = (size_t) c;
                dryDelay.pushSample (c, buffer.getSample (c, i));
                restDelay.pushSample (c, rest.getSample (c, i));
                const float dry = dryDelay.popSample (c, (float) osLatency);
                const float processed = tilt[k] (dc[k] (wet.getSample (c, i), r)) + restDelay.popSample (c, (float) osLatency);
                padDelay.pushSample (c, dry + (processed - dry) * m);
                buffer.setSample (c, i, padDelay.popSample (c, (float) (maxLatency - osLatency)));
            }
        }
    }

private:
    Param on, type, drive, tone, mix, lo, hi, oversample, hq, bias, dynamics;
    float follower = 0.0f;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2, os4;
    Delay dryDelay, restDelay, padDelay;
    juce::dsp::StateVariableTPTFilter<float> hp, lp;
    Buffer wet, rest;
    std::array<Tilt, 2> tilt;
    std::array<DcBlock, 2> dc;
    juce::LinearSmoothedValue<float> amountSmooth, gainSmooth;
    double sr = 44100.0;
    int maxLatency = 0;
};
}
