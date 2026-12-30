#pragma once
#include "Common.h"

namespace fx
{
// Stereo echo: tempo sync, ping-pong, filtered feedback, grains / pitch / reverse,
// freeze, scrub, varispeed, ducking, output EQ, compressor and clipper.
class Echo
{
public:
    static constexpr int scopeSize = 160;

    explicit Echo (State& s) : on (s, params::echoOn), mix (s, params::echoMix), sync (s, params::echoSync), time (s, params::echoTime),
        feedback (s, params::echoFeedback), offset (s, params::echoOffset), dotL (s, params::echoDotL), dotR (s, params::echoDotR),
        scrub (s, params::echoScrub), width (s, params::echoWidth), ping (s, params::echoPing), duck (s, params::echoDuck),
        smooth (s, params::echoSmooth), loCut (s, params::echoLoCut), hiCut (s, params::echoHiCut), flux (s, params::echoFlux),
        grains (s, params::echoGrains), pitch (s, params::echoPitch), reverse (s, params::echoReverse), freeze (s, params::echoFreeze),
        input (s, params::echoInput), varispeed (s, params::echoVarispeed), eqOn (s, params::echoEqOn), eqLo (s, params::echoEqLo),
        eqHi (s, params::echoEqHi), loShape (s, params::echoLoShape), hiShape (s, params::echoHiShape), comp (s, params::echoComp),
        clip (s, params::echoClip), output (s, params::echoOutput), type (s, params::echoType) {}

    // Note length (0..5 = 1/32 .. 1/1) chosen by the Time knob and the L/R offset.
    static int division (float timeValue, float offsetValue, int channel)
    {
        const float shift = channel == 0 ? juce::jmin (0.0f, offsetValue) : -juce::jmax (0.0f, offsetValue);
        return juce::jlimit (0, 5, juce::roundToInt (timeValue * 5.0f) + juce::roundToInt (shift * 2.0f));
    }
    static float freeSeconds (float timeValue, float offsetValue, int channel)
    {
        const float shift = channel == 0 ? juce::jmin (0.0f, offsetValue) : -juce::jmax (0.0f, offsetValue);
        return 0.01f * std::pow (200.0f, timeValue) * (1.0f + 0.5f * shift);
    }

    static float slapSeconds (float timeValue, float offsetValue, int channel)
    {
        const float shift = channel == 0 ? juce::jmin (0.0f, offsetValue) : -juce::jmax (0.0f, offsetValue);
        return (0.06f + 0.12f * timeValue) * (1.0f + 0.4f * shift);
    }

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sr = spec.sampleRate;
        for (auto& l : lines) l.assign ((size_t) (sr * 9.0), 0.0f);
        for (auto* f : { &fbHp, &fbLp, &eqHp, &eqLp, &eqHp2, &eqLp2 }) f->prepare (spec);
        colourLp = colourHp = {};
        for (auto* f : { &fbHp, &eqHp, &eqHp2 }) f->setType (juce::dsp::StateVariableTPTFilterType::highpass);
        for (auto* f : { &fbLp, &eqLp, &eqLp2 }) f->setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        wetGain.reset (sr, 0.05); sendGain.reset (sr, 0.03); outGain.reset (sr, 0.03);
        reset();
    }
    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        for (auto* f : { &fbHp, &fbLp, &eqHp, &eqLp, &eqHp2, &eqLp2 }) f->reset();
        delay = {}; jitter = {}; phase = 0.0f; pos = 0; duckEnv = compEnv = fluxPhase = fluxNoise = fluxTarget = scrubNow = 0.0f;
        fluxCount = scopeCount = 0; scopePeak = {}; dirty = false; colourLp = colourHp = held = {}; holdCount = 0; modPhase = 0.0f;
        for (auto& c : scope) for (auto& v : c) v = 0.0f;
        inPeak = outPeak = reduction = 0.0f;
    }
    void kill() { killRequest = true; } // UI thread: empties the echo

    void process (Buffer& buffer, int n, double bpm)
    {
        if (killRequest.exchange (false)) reset();
        const bool enabled = on.on(), frozen = freeze.on();
        wetGain.setTargetValue (enabled ? mix() : 0.0f);
        if (! enabled && ! wetGain.isSmoothing())
        {
            if (dirty) reset();
            return;
        }
        dirty = true;
        sendGain.setTargetValue (enabled && ! frozen ? juce::Decibels::decibelsToGain (input()) : 0.0f);
        outGain.setTargetValue (juce::Decibels::decibelsToGain (output()));

        const float speed = std::pow (2.0f, varispeed());
        const float beat = 60.0f / (float) (bpm > 0.0 ? bpm : 120.0);
        const std::array<float, 6> beats { 0.125f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
        std::array<float, 2> target {};
        for (int c = 0; c < 2; ++c)
        {
            float seconds = sync.on() ? beats[(size_t) division (time(), offset(), c)] * beat * ((c == 0 ? dotL : dotR).on() ? 1.5f : 1.0f)
                                      : freeSeconds (time(), offset(), c);
            target[(size_t) c] = juce::jlimit (32.0f, (float) sr * 6.0f, seconds / speed * (float) sr);
            if (delay[(size_t) c] <= 0.0f) delay[(size_t) c] = target[(size_t) c];
        }

        const int kind = juce::jlimit (0, 11, type.index()); // order of the Echo Type parameter
        if (kind == 3)
            for (int c = 0; c < 2; ++c) target[(size_t) c] = slapSeconds (time(), offset(), c) / speed * (float) sr;
        const float colourLpK = onePole (juce::jmin ((float) sr * 0.45f, std::array<float, 12> { 20000, 2800, 4500, 6000, 6000, 3000, 1800, 3000, 2200, 5000, 3000, 3800 }[(size_t) kind]), sr);
        const float colourHpK = onePole (std::array<float, 12> { 1, 60, 150, 100, 80, 350, 250, 200, 200, 120, 600, 120 }[(size_t) kind], sr);
        const float colourDrive = std::array<float, 12> { 0, 1.4f, 1.8f, 1.1f, 5.0f, 1.5f, 2.2f, 1.5f, 2.5f, 1.6f, 3.0f, 1.7f }[(size_t) kind];
        const float modDepth = std::array<float, 12> { 0, 0.0006f, 0.0012f, 0, 0, 0.0004f, 0.0005f, 0.0028f, 0.0003f, 0.0008f, 0, 0.002f }[(size_t) kind] * (float) sr;
        const float glide = 1.0f - std::exp (-1.0f / ((0.005f + smooth() * 0.6f) * (float) sr));
        const float scrubK = 1.0f - std::exp (-1.0f / (0.04f * (float) sr));
        const float nyq = (float) sr * 0.45f;
        fbHp.setCutoffFrequency (juce::jmin (loCut(), nyq));
        fbLp.setCutoffFrequency (juce::jmin (hiCut(), nyq));
        for (auto* f : { &eqHp, &eqHp2 }) f->setCutoffFrequency (juce::jmin (eqLo(), nyq));
        for (auto* f : { &eqLp, &eqLp2 }) f->setCutoffFrequency (juce::jmin (eqHi(), nyq));
        eqHp.setResonance (loShape.index() == 1 ? 1.6f : 0.707f);

        const float ratio = std::pow (2.0f, pitch() / 12.0f) * (reverse.on() ? -1.0f : 1.0f);
        const float grainLength = 0.09f * (float) sr;
        const float grainMix = (pitch() != 0.0f || reverse.on()) ? 1.0f : grains();
        const float fb = feedback() * (kind == 3 ? 0.4f : (kind == 6 ? 1.1f : 1.0f)), pp = ping(), comping = comp();
        const float threshold = juce::jmap (comping, 1.0f, 0.06f), makeup = 1.0f + comping * 2.0f;
        const float attack = onePole (60.0f, sr), release = onePole (2.0f, sr);
        const int channels = juce::jmin (2, buffer.getNumChannels()), size = (int) lines[0].size();
        float inMax = 0.0f, outMax = 0.0f, gr = 1.0f;

        auto read = [this, size] (int c, float d)
        {
            float r = (float) pos - juce::jlimit (2.0f, (float) (size - 4), d);
            if (r < 0.0f) r += (float) size;
            const int a = (int) r;
            const float f = r - (float) a;
            return lines[(size_t) c][(size_t) (a % size)] * (1.0f - f) + lines[(size_t) c][(size_t) ((a + 1) % size)] * f;
        };

        for (int i = 0; i < n; ++i)
        {
            scrubNow += scrubK * (scrub() - scrubNow);
            if (--fluxCount <= 0) { fluxCount = (int) (sr * 0.08); fluxTarget = rng.nextFloat() * 2.0f - 1.0f; }
            fluxNoise += 0.0006f * (fluxTarget - fluxNoise);
            fluxPhase += 0.9f / (float) sr; if (fluxPhase >= 1.0f) fluxPhase -= 1.0f;
            const float wobble = flux() * (float) sr * 0.004f * (std::sin (juce::MathConstants<float>::twoPi * fluxPhase) + fluxNoise);

            modPhase += (kind == 2 ? 1.3f : 0.7f) / (float) sr; if (modPhase >= 1.0f) modPhase -= 1.0f;
            if (--holdCount < 0) holdCount = 3;
            const float before = phase;
            phase += 1.0f / grainLength; if (phase >= 1.0f) phase -= 1.0f;
            if (phase < before)                       jitter[0] = rng.nextFloat();
            if (before < 0.5f && phase >= 0.5f)       jitter[1] = rng.nextFloat();

            std::array<float, 2> in {}, echo {};
            float level = 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                in[(size_t) c] = buffer.getSample (juce::jmin (c, channels - 1), i);
                level = juce::jmax (level, std::abs (in[(size_t) c]));
            }
            const float send = sendGain.getNextValue();
            inMax = juce::jmax (inMax, level * send);

            for (int c = 0; c < 2; ++c)
            {
                const auto k = (size_t) c;
                delay[k] += glide * (target[k] - delay[k]);
                const float d = delay[k] * (1.0f + 0.5f * scrubNow) + wobble
                              + modDepth * std::sin (juce::MathConstants<float>::twoPi * (modPhase + 0.25f * (float) c));
                float y = read (c, d);
                if (grainMix > 0.0f)
                {
                    float sum = 0.0f;
                    for (int g = 0; g < 2; ++g)
                    {
                        float p = phase + 0.5f * (float) g; if (p >= 1.0f) p -= 1.0f;
                        const float window = std::sin (juce::MathConstants<float>::pi * p);
                        const float scatter = jitter[(size_t) g] * grains() * juce::jmin (d * 0.5f, 0.25f * (float) sr);
                        const float at = d + scatter + grainLength * juce::jmax (0.0f, ratio - 1.0f) + p * grainLength * (1.0f - ratio);
                        sum += read (c, at) * window * window;
                    }
                    y += (sum - y) * grainMix;
                }
                if (kind == 9) y = (y + read (c, d * 0.6667f) * 0.6f + read (c, d * 0.3333f) * 0.45f) * 0.6f; // three tape heads
                echo[k] = y;
            }

            for (int c = 0; c < 2; ++c)
            {
                const auto k = (size_t) c;
                float w;
                if (frozen) w = read (c, delay[k]); // exact loop, nothing added or removed
                else
                {
                    const float back = fbLp.processSample (c, fbHp.processSample (c, echo[k] * (1.0f - pp) + echo[1 - k] * pp));
                    const float mono = 0.5f * (in[0] + in[1]);
                    const float dryIn = in[k] * (1.0f - pp) + (c == 0 ? mono : 0.0f) * pp;
                    w = dryIn * send + back * fb;
                    if (kind != 0) // each repeat passes through the machine once more
                    {
                        colourLp[k] += colourLpK * (w - colourLp[k]);
                        colourHp[k] += colourHpK * (colourLp[k] - colourHp[k]);
                        w = std::tanh ((colourLp[k] - colourHp[k]) * colourDrive) / colourDrive;
                        if (kind == 5 || kind == 8) { if (holdCount == 0) held[k] = std::round (w * 96.0f) / 96.0f; w = held[k]; }
                    }
                    if (std::abs (w) > 0.8f) w = std::copysign (0.8f + 0.4f * std::tanh ((std::abs (w) - 0.8f) * 2.5f), w);
                }
                lines[k][(size_t) pos] = w;
            }
            pos = (pos + 1) % size;

            std::array<float, 2> wet = echo;
            if (eqOn.on())
                for (int c = 0; c < 2; ++c)
                {
                    auto& x = wet[(size_t) c];
                    x = eqLp.processSample (c, eqHp.processSample (c, x));
                    const float steep = eqLp2.processSample (c, x);
                    if (hiShape.index() == 1) x = steep;
                    eqHp2.processSample (c, x);
                }

            const float mid = 0.5f * (wet[0] + wet[1]), side = 0.5f * (wet[0] - wet[1]) * width();
            wet = { mid + side, mid - side };

            duckEnv += (level > duckEnv ? attack : release) * (level - duckEnv);
            const float ducked = 1.0f - duck() * juce::jlimit (0.0f, 1.0f, duckEnv * 5.0f);
            const float peak = juce::jmax (std::abs (wet[0]), std::abs (wet[1]));
            compEnv += (peak > compEnv ? attack : release) * (peak - compEnv);
            const float reduce = (comping > 0.0f && compEnv > threshold) ? std::pow (threshold / compEnv, 0.75f) : 1.0f;
            gr = juce::jmin (gr, reduce);
            const float g = ducked * reduce * makeup * outGain.getNextValue();
            const float amount = wetGain.getNextValue();

            for (int c = 0; c < channels; ++c)
            {
                float x = (channels == 1 ? 0.5f * (wet[0] + wet[1]) : wet[(size_t) c]) * g;
                if (clip.on()) x = std::tanh (x * 1.5f) / 1.5f;
                x *= amount;
                outMax = juce::jmax (outMax, std::abs (x));
                buffer.addSample (c, i, x);
                scopePeak[(size_t) c] = juce::jmax (scopePeak[(size_t) c], std::abs (x));
            }

            if (++scopeCount >= (int) (sr * 0.025)) // 4 s of history
            {
                const int w = scopePos.load();
                for (size_t c = 0; c < 2; ++c) scope[c][(size_t) w] = scopePeak[channels == 1 ? 0 : c];
                scopePos = (w + 1) % scopeSize;
                scopeCount = 0; scopePeak = {};
            }
        }
        inPeak = inMax; outPeak = outMax; reduction = juce::jmax (reduction.load(), -juce::Decibels::gainToDecibels (gr));
    }

    std::array<std::array<std::atomic<float>, scopeSize>, 2> scope {};
    std::atomic<int> scopePos { 0 };
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, reduction { 0.0f };

private:
    Param on, mix, sync, time, feedback, offset, dotL, dotR, scrub, width, ping, duck, smooth, loCut, hiCut, flux, grains,
          pitch, reverse, freeze, input, varispeed, eqOn, eqLo, eqHi, loShape, hiShape, comp, clip, output, type;
    std::array<float, 2> colourLp {}, colourHp {}, held {};
    float modPhase = 0;
    int holdCount = 0;
    std::array<std::vector<float>, 2> lines;
    juce::dsp::StateVariableTPTFilter<float> fbHp, fbLp, eqHp, eqLp, eqHp2, eqLp2;
    juce::LinearSmoothedValue<float> wetGain, sendGain, outGain;
    juce::Random rng;
    std::array<float, 2> delay {}, jitter {}, scopePeak {};
    std::atomic<bool> killRequest { false };
    double sr = 44100.0;
    float phase = 0, duckEnv = 0, compEnv = 0, fluxPhase = 0, fluxNoise = 0, fluxTarget = 0, scrubNow = 0;
    int pos = 0, fluxCount = 0, scopeCount = 0;
    bool dirty = false;
};
}
