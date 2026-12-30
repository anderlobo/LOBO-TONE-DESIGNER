#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace params
{
#define ID(n) inline constexpr auto n = #n;
ID(magnitude) ID(inGain) ID(outGain) ID(masterMix) ID(width) ID(bypass) ID(oversample) ID(hq)
ID(toneBass) ID(toneLowMid) ID(toneMid) ID(toneHighMid) ID(toneTreble)
ID(noiseOn) ID(noiseType) ID(noiseAmount) ID(noiseTone) ID(noiseMix) ID(noiseDucking) ID(noiseWidth) ID(noiseGate) ID(noiseLo) ID(noiseHi)
ID(wobbleOn) ID(wobbleType) ID(wobbleAmount) ID(wobbleDepth) ID(wobbleRate) ID(wobbleSync) ID(wobbleStereo)
ID(distortOn) ID(distortType) ID(distortDrive) ID(distortTone) ID(distortMix) ID(distortLo) ID(distortHi)
ID(digitalOn) ID(digitalType) ID(digitalBits) ID(digitalCrush) ID(digitalRate) ID(digitalSmooth) ID(digitalMix)
ID(spaceOn) ID(spaceType) ID(spaceSize) ID(spaceDecay) ID(spaceMix) ID(spaceLo) ID(spaceHi)
ID(magneticOn) ID(magneticType) ID(magneticSaturation) ID(magneticWarmth) ID(magneticMix) ID(magneticDropouts) ID(magneticStereo)
ID(echoOn) ID(echoMix) ID(echoSync) ID(echoTime) ID(echoFeedback) ID(echoOffset) ID(echoDotL) ID(echoDotR)
ID(echoScrub) ID(echoWidth) ID(echoPing) ID(echoDuck) ID(echoSmooth) ID(echoLoCut) ID(echoHiCut) ID(echoFlux)
ID(echoGrains) ID(echoPitch) ID(echoReverse) ID(echoFreeze) ID(echoInput) ID(echoVarispeed) ID(echoEqOn)
ID(echoEqLo) ID(echoEqHi) ID(echoLoShape) ID(echoHiShape) ID(echoComp) ID(echoClip) ID(echoOutput)
ID(wobbleDrift) ID(wobbleFlutterRate) ID(distortBias) ID(distortDyn) ID(digitalJitter) ID(digitalPre)
ID(magneticHiss) ID(magneticBump) ID(magneticCrosstalk) ID(magneticAge)
ID(spacePre) ID(spaceTone) ID(spaceDamp) ID(spaceMod) ID(spaceVintage) ID(spaceWidth) ID(spaceDuck)
ID(echoType)
ID(revOn) ID(revMode) ID(revSync) ID(revDiv) ID(revTime) ID(revMix) ID(revFeedback) ID(revFade) ID(revTone) ID(revChance) ID(revWidth)
ID(choOn) ID(choMode) ID(choSync) ID(choDiv) ID(choRate) ID(choDepth) ID(choDelay) ID(choFeedback) ID(choWidth) ID(choTone) ID(choMix)
ID(treOn) ID(treMode) ID(treSync) ID(treDiv) ID(treRate) ID(treDepth) ID(treShape) ID(treSmooth) ID(trePhase) ID(trePattern) ID(treMix)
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

    onOff (noiseOn, "Noise On", false);
    choice (noiseType, "Noise Type", { "Vinyl", "Vinyl Dirty", "Tape", "Cassette", "VHS", "Ambient", "Rain", "Radio", "Hum 60 Hz", "Static", "Projector", "Wind", "Ocean", "Digital Hiss" });
    pct (noiseAmount, "Noise Amount", 0.1f); pct (noiseTone, "Noise Tone", 0.5f); pct (noiseMix, "Noise Mix", 0.5f);
    pct (noiseDucking, "Noise Ducking", 0.3f);

    onOff (wobbleOn, "Wobble On", true);
    choice (wobbleType, "Wobble Type", { "Wow & Flutter", "Wow", "Flutter", "Warped Record", "Broken Tape", "Vibrato", "Drunk", "Seasick" });
    pct (wobbleAmount, "Wobble Amount", 0.35f); pct (wobbleDepth, "Wobble Depth", 0.5f);
    unit (wobbleRate, "Wobble Rate", { 0.1f, 4.0f, 0.01f, 0.5f }, 0.6f, " Hz", 2);
    onOff (wobbleSync, "Wobble Sync", false); onOff (wobbleStereo, "Wobble Stereo", false);

    onOff (distortOn, "Distort On", true);
    choice (distortType, "Distort Type", { "Tube", "Tape", "Pre", "Fuzz", "Transformer", "Console", "Diode", "Germanium", "Hard Clip", "Rectify", "Octave Fuzz", "Soft Warm" });
    pct (distortDrive, "Drive", 0.25f); pct (distortTone, "Distort Tone", 0.5f); pct (distortMix, "Distort Mix", 1.0f);
    hz (distortLo, "Distort Focus Lo", 20.0f); hz (distortHi, "Distort Focus Hi", 20000.0f);

    onOff (digitalOn, "Digital On", true);
    choice (digitalType, "Digital Type", { "Bit Crush", "Sample Hold", "Lo-Fi", "SP-12", "MPC60", "Game Boy", "Telephone", "Ring Mod", "Alias" });
    choice (digitalBits, "Bits", { "12", "8", "6", "4" });
    pct (digitalCrush, "Crush", 0.15f); pct (digitalRate, "Rate", 0.15f);
    pct (digitalSmooth, "Smooth", 0.2f); pct (digitalMix, "Digital Mix", 0.35f);

    onOff (spaceOn, "Space On", true);
    choice (spaceType, "Space Type", { "Plate", "Room", "Hall", "Spring", "Chamber", "Auditorium", "Cathedral", "Ambient", "Vintage 80s", "Bathroom", "Tunnel", "Arena", "Studio", "Gated", "Vocal Plate" });
    pct (spaceSize, "Size", 0.4f); pct (spaceDecay, "Decay", 0.4f); pct (spaceMix, "Space Mix", 0.2f);
    hz (spaceLo, "Space Low Cut", 120.0f); hz (spaceHi, "Space High Cut", 12000.0f);

    onOff (magneticOn, "Magnetic On", true);
    choice (magneticType, "Magnetic Type", { "Tape", "Cassette", "Reel", "VHS", "Wire", "Dictaphone", "4-Track", "Broken Deck", "Cinema", "AM Radio" });
    pct (magneticSaturation, "Saturation", 0.35f); pct (magneticWarmth, "Warmth", 0.4f); pct (magneticMix, "Magnetic Mix", 1.0f);
    pct (magneticDropouts, "Dropouts", 0.0f); onOff (magneticStereo, "Magnetic Stereo", false);

    onOff (echoOn, "Echo On", false); pct (echoMix, "Echo", 0.35f);
    onOff (echoSync, "Echo Sync", true); pct (echoTime, "Echo Time", 0.4f); pct (echoFeedback, "Feedback", 0.4f, 1.1f);
    unit (echoOffset, "L/R Offset", { -1.0f, 1.0f, 0.01f }, 0.0f, "", 2);
    onOff (echoDotL, "Dotted L", true); onOff (echoDotR, "Dotted R", true);
    unit (echoScrub, "Scrub", { -1.0f, 1.0f, 0.01f }, 0.0f, "", 2);
    pct (echoWidth, "Echo Width", 1.0f, 2.0f); pct (echoPing, "Ping Pong", 0.0f); pct (echoDuck, "Duck", 0.0f);
    pct (echoSmooth, "Smooth", 0.35f);
    hz (echoLoCut, "Feedback Low Cut", 120.0f); hz (echoHiCut, "Feedback High Cut", 7000.0f);
    pct (echoFlux, "Flux", 0.0f); pct (echoGrains, "Grains", 0.0f);
    unit (echoPitch, "Pitch", { -12.0f, 12.0f, 1.0f }, 0.0f, " st", 0);
    onOff (echoReverse, "Reverse", false); onOff (echoFreeze, "Freeze", false);
    db (echoInput, "Echo Input", 24.0f);
    unit (echoVarispeed, "Varispeed", { -1.0f, 1.0f, 0.01f }, 0.0f, " oct", 2);
    onOff (echoEqOn, "Echo EQ", false); hz (echoEqLo, "EQ Low Cut", 150.0f); hz (echoEqHi, "EQ High Cut", 8000.0f);
    choice (echoLoShape, "Low Shape", { "Soft", "Resonant" }); choice (echoHiShape, "High Shape", { "Soft", "Steep" });
    pct (echoComp, "Compress", 0.0f); onOff (echoClip, "Clip", false); db (echoOutput, "Echo Output", 24.0f);

    pct (noiseWidth, "Noise Width", 1.0f); onOff (noiseGate, "Auto Gate", false);
    hz (noiseLo, "Noise Low Cut", 20.0f); hz (noiseHi, "Noise High Cut", 20000.0f);
    pct (wobbleDrift, "Drift", 0.25f); unit (wobbleFlutterRate, "Flutter Rate", { 3.0f, 14.0f, 0.1f }, 7.3f, " Hz", 1);
    pct (distortBias, "Bias", 0.0f); pct (distortDyn, "Dynamics", 0.0f);
    pct (digitalJitter, "Jitter", 0.0f); hz (digitalPre, "Pre Filter", 20000.0f);
    pct (magneticHiss, "Tape Hiss", 0.0f); pct (magneticBump, "Head Bump", 0.5f); pct (magneticCrosstalk, "Crosstalk", 0.0f); pct (magneticAge, "Age", 0.0f);
    unit (spacePre, "Pre Delay", { 0.0f, 250.0f, 1.0f, 0.5f }, 0.0f, " ms", 0);
    pct (spaceTone, "Reverb Tone", 0.5f); pct (spaceDamp, "Damping", 0.5f); pct (spaceMod, "Modulation", 0.15f);
    pct (spaceVintage, "Vintage", 0.2f); pct (spaceWidth, "Reverb Width", 1.0f, 2.0f); pct (spaceDuck, "Reverb Duck", 0.0f);
    choice (echoType, "Echo Type", { "Digital", "Analog", "Tape", "Slap", "Saturado", "Lo-Fi", "Dub", "Oil Can", "Bucket", "Space Echo", "Radio", "Cassette" });

    const StringArray divs { "1/16", "1/8", "1/4", "1/2", "1/1", "2/1" };
    onOff (revOn, "Reverse On", false); choice (revMode, "Reverse Mode", { "Reverse", "Swell", "Octave Up", "Half Speed", "Stutter", "Texture", "Backspin", "Tape Stop", "Double Time", "Glitch" });
    onOff (revSync, "Reverse Sync", true); choice (revDiv, "Reverse Division", divs, 2);
    unit (revTime, "Reverse Length", { 50.0f, 3000.0f, 1.0f, 0.5f }, 500.0f, " ms", 0);
    pct (revMix, "Reverse Mix", 0.6f); pct (revFeedback, "Reverse Feedback", 0.0f, 0.9f); pct (revFade, "Softness", 0.25f);
    hz (revTone, "Reverse Tone", 12000.0f); pct (revChance, "Chance", 1.0f); pct (revWidth, "Reverse Width", 0.0f);

    onOff (choOn, "Chorus On", false); choice (choMode, "Chorus Mode", { "Classic", "Ensemble", "Dimension", "Vibrato", "Flanger", "Jet", "Juno I", "Juno II", "Detune" });
    onOff (choSync, "Chorus Sync", false); choice (choDiv, "Chorus Division", divs, 4);
    unit (choRate, "Chorus Rate", { 0.05f, 8.0f, 0.01f, 0.4f }, 0.8f, " Hz", 2);
    pct (choDepth, "Chorus Depth", 0.5f); unit (choDelay, "Chorus Delay", { 2.0f, 30.0f, 0.1f }, 12.0f, " ms", 1);
    pct (choFeedback, "Chorus Feedback", 0.0f, 0.9f); pct (choWidth, "Chorus Width", 1.0f, 2.0f);
    hz (choTone, "Chorus Tone", 12000.0f); pct (choMix, "Chorus Mix", 0.5f);

    onOff (treOn, "Tremolo On", false); choice (treMode, "Tremolo Mode", { "Smooth", "Vibey", "Gated", "Auto Pan", "Harmonic", "Choppy", "Optical", "Ping Gate", "Random" });
    onOff (treSync, "Tremolo Sync", true); choice (treDiv, "Tremolo Division", { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32" }, 2);
    unit (treRate, "Tremolo Rate", { 0.1f, 20.0f, 0.01f, 0.4f }, 5.0f, " Hz", 2);
    pct (treDepth, "Tremolo Depth", 0.7f); choice (treShape, "Shape", { "Sine", "Triangle", "Square", "Saw" });
    pct (treSmooth, "Tremolo Smooth", 0.2f); unit (trePhase, "Stereo Phase", { 0.0f, 180.0f, 1.0f }, 0.0f, " deg", 0);
    choice (trePattern, "Gate Pattern", { "Pulse", "Offbeat", "Trance", "Gallop", "Tresillo", "Dembow", "Four Floor", "Half Time", "Sidechain", "Swing", "Morse", "Build Up", "Clave", "Stutter" });
    pct (treMix, "Tremolo Mix", 1.0f);
    return l;
}
}
