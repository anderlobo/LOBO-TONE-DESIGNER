#pragma once
#include "DSP/Noise.h"
#include "DSP/Wobble.h"
#include "DSP/Distort.h"
#include "DSP/Digital.h"
#include "DSP/Space.h"
#include "DSP/Magnetic.h"
#include "DSP/Echo.h"
#include "DSP/Reverse.h"
#include "DSP/Chorus.h"
#include "DSP/Tremolo.h"
#include "PresetManager.h"

class LoboProcessor final : public juce::AudioProcessor
{
public:
    LoboProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (params::bypass); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override               { return true; }
    const juce::String getName() const override   { return "LOBO Tone Designer"; }
    bool acceptsMidi() const override             { return false; }
    bool producesMidi() const override            { return false; }
    double getTailLengthSeconds() const override  { return 30.0; }
    int getNumPrograms() override                 { return 1; }
    int getCurrentProgram() override              { return 0; }
    void setCurrentProgram (int) override         {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts { *this, nullptr, "PARAMS", params::createLayout() };
    Chain chain { apvts };
    PresetManager presets { apvts, chain };
    std::atomic<float> levelL { 0.0f }, levelR { 0.0f }; // output RMS for the VU meters
    fx::Echo echo { apvts };

private:
    void processChunk (juce::AudioBuffer<float>&, int, double, double);
    void updateEq (int);

    fx::Noise noise { apvts };     fx::Wobble wobble { apvts };
    fx::Distort distort { apvts }; fx::Digital digital { apvts };
    fx::Space space { apvts };     fx::Magnetic magnetic { apvts };
    fx::Reverse reverse { apvts }; fx::Chorus chorus { apvts };
    fx::Tremolo tremolo { apvts };
    Chain::Order lastOrder {};
    juce::LinearSmoothedValue<float> orderFade;

    using Filter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    std::array<Filter, 5> eq;
    std::array<juce::LinearSmoothedValue<float>, 5> eqDb;
    fx::Delay dryDelay;
    juce::AudioBuffer<float> dry;
    juce::LinearSmoothedValue<float> inGain, outGain, mixSmooth, widthSmooth, bypassSmooth;
    double sr = 44100.0;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoboProcessor)
};
