#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace params
{
#define ID(n) inline constexpr auto n = #n;
ID(magnitude) ID(inGain) ID(outGain) ID(masterMix) ID(width) ID(bypass) ID(oversample) ID(hq)
ID(toneBass) ID(toneLowMid) ID(toneMid) ID(toneHighMid) ID(toneTreble)
ID(noiseOn) ID(noiseType) ID(noiseAmount) ID(noiseTone) ID(noiseMix) ID(noisePost) ID(noiseDucking)
ID(wobbleOn) ID(wobbleType) ID(wobbleAmount) ID(wobbleDepth) ID(wobbleRate) ID(wobbleSync) ID(wobbleStereo)
ID(distortOn) ID(distortType) ID(distortDrive) ID(distortTone) ID(distortMix) ID(distortLo) ID(distortHi)
ID(digitalOn) ID(digitalType) ID(digitalBits) ID(digitalCrush) ID(digitalRate) ID(digitalSmooth) ID(digitalMix)
ID(spaceOn) ID(spaceType) ID(spaceSize) ID(spaceDecay) ID(spaceMix) ID(spaceLo) ID(spaceHi)
ID(magneticOn) ID(magneticType) ID(magneticSaturation) ID(magneticWarmth) ID(magneticMix) ID(magneticDropouts) ID(magneticStereo)
#undef ID

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto pct = [&l] (const char* id, const char* name, float def, float max = 1.0f)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, max, 0.001f), def,
               AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };
    auto unit = [&l] (const char* id, const char* name, NormalisableRange<float> r, float def, String suffix, int decimals)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
               AudioParameterFloatAttributes().withStringFromValueFunction ([suffix, decimals] (float v, int)
               { return (decimals == 0 ? String (roundToInt (v)) : String (v, decimals)) + suffix; })));
    };
    auto db = [&unit] (const char* id, const char* name, float range) { unit (id, name, { -range, range, 0.1f }, 0.0f, " dB", 1); };
    auto hz = [&unit] (const char* id, const char* name, float def) { unit (id, name, { 20.0f, 20000.0f, 1.0f, 0.3f }, def, " Hz", 0); };
    auto onOff = [&l] (const char* id, const char* name, bool def) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&l] (const char* id, const char* name, StringArray items, int def = 0)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    pct (magnitude, "Magnitude", 1.0f);
    db (inGain, "Input", 24.0f); db (outGain, "Output", 24.0f);
    pct (masterMix, "Mix", 1.0f); pct (width, "Width", 1.0f, 2.0f);
    onOff (bypass, "Bypass", false); onOff (oversample, "Oversample", true); onOff (hq, "HQ", false);

    db (toneBass, "Bass", 12.0f); db (toneLowMid, "Low Mid", 12.0f); db (toneMid, "Mid", 12.0f);
    db (toneHighMid, "High Mid", 12.0f); db (toneTreble, "Treble", 12.0f);

    onOff (noiseOn, "Noise On", true);
    choice (noiseType, "Noise Type", { "Vinyl", "Vinyl Dirty", "Tape", "Cassette", "VHS", "Ambient" });
    pct (noiseAmount, "Noise Amount", 0.35f); pct (noiseTone, "Noise Tone", 0.5f); pct (noiseMix, "Noise Mix", 0.5f);
    onOff (noisePost, "Noise Post", true); pct (noiseDucking, "Noise Ducking", 0.3f);

    onOff (wobbleOn, "Wobble On", true);
    choice (wobbleType, "Wobble Type", { "Wow & Flutter", "Wow", "Flutter" });
    pct (wobbleAmount, "Wobble Amount", 0.35f); pct (wobbleDepth, "Wobble Depth", 0.5f);
    unit (wobbleRate, "Wobble Rate", { 0.1f, 4.0f, 0.01f, 0.5f }, 0.6f, " Hz", 2);
    onOff (wobbleSync, "Wobble Sync", false); onOff (wobbleStereo, "Wobble Stereo", false);

    onOff (distortOn, "Distort On", true);
    choice (distortType, "Distort Type", { "Tube", "Tape", "Pre", "Fuzz" });
    pct (distortDrive, "Drive", 0.25f); pct (distortTone, "Distort Tone", 0.5f); pct (distortMix, "Distort Mix", 1.0f);
    hz (distortLo, "Distort Focus Lo", 20.0f); hz (distortHi, "Distort Focus Hi", 20000.0f);

    onOff (digitalOn, "Digital On", true);
    choice (digitalType, "Digital Type", { "Bit Crush", "Sample Hold", "Lo-Fi" });
    choice (digitalBits, "Bits", { "12", "8", "6", "4" });
    pct (digitalCrush, "Crush", 0.15f); pct (digitalRate, "Rate", 0.15f);
    pct (digitalSmooth, "Smooth", 0.2f); pct (digitalMix, "Digital Mix", 0.35f);

    onOff (spaceOn, "Space On", true);
    choice (spaceType, "Space Type", { "Plate", "Room", "Hall", "Spring" });
    pct (spaceSize, "Size", 0.4f); pct (spaceDecay, "Decay", 0.4f); pct (spaceMix, "Space Mix", 0.2f);
    hz (spaceLo, "Space Low Cut", 120.0f); hz (spaceHi, "Space High Cut", 12000.0f);

    onOff (magneticOn, "Magnetic On", true);
    choice (magneticType, "Magnetic Type", { "Tape", "Cassette", "Reel", "VHS" });
    pct (magneticSaturation, "Saturation", 0.35f); pct (magneticWarmth, "Warmth", 0.4f); pct (magneticMix, "Magnetic Mix", 1.0f);
    pct (magneticDropouts, "Dropouts", 0.0f); onOff (magneticStereo, "Magnetic Stereo", false);
    return l;
}
}
