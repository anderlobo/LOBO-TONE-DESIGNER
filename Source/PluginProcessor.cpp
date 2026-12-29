#include "PluginProcessor.h"
#include "PluginEditor.h"

LoboProcessor::LoboProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

bool LoboProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && out == l.getMainInputChannelSet();
}

void LoboProcessor::prepareToPlay (double sampleRate, int block)
{
    sr = sampleRate;
    maxBlock = juce::jmax (1, block);
    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };

    noise.prepare (sr); wobble.prepare (sr); distort.prepare (spec);
    digital.prepare (sr); space.prepare (spec); magnetic.prepare (spec); echo.prepare (spec);
    reverse.prepare (sr); chorus.prepare (sr); tremolo.prepare (sr);
    lastOrder = chain.get();
    orderFade.reset (sr, 0.03);
    orderFade.setCurrentAndTargetValue (1.0f);

    const int latency = wobble.latency() + distort.latency();
    setLatencySamples (latency);
    dryDelay.setMaximumDelayInSamples (latency + 4);
    dryDelay.prepare (spec);
    dry.setSize ((int) spec.numChannels, maxBlock);

    for (auto& g : eqDb) g.reset (sr, 0.05);
    updateEq (maxBlock);
    for (auto& f : eq) f.prepare (spec);

    for (auto* s : { &inGain, &outGain, &mixSmooth, &widthSmooth, &bypassSmooth }) s->reset (sr, 0.03);
    auto value = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (value (params::inGain)));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (value (params::outGain)));
    mixSmooth.setCurrentAndTargetValue (value (params::masterMix));
    widthSmooth.setCurrentAndTargetValue (value (params::width));
    bypassSmooth.setCurrentAndTargetValue (value (params::bypass));
}

// ArrayCoefficients writes into the existing object: no allocation on the audio thread.
void LoboProcessor::updateEq (int n)
{
    using C = juce::dsp::IIR::ArrayCoefficients<float>;
    const std::array<const char*, 5> ids { params::toneBass, params::toneLowMid, params::toneMid, params::toneHighMid, params::toneTreble };
    std::array<float, 5> g {};
    for (size_t i = 0; i < 5; ++i)
    {
        eqDb[i].setTargetValue (apvts.getRawParameterValue (ids[i])->load());
        g[i] = juce::Decibels::decibelsToGain (eqDb[i].skip (n));
    }
    *eq[0].state = C::makeLowShelf (sr, 100.0f, 0.707f, g[0]);
    *eq[1].state = C::makePeakFilter (sr, 300.0f, 0.8f, g[1]);
    *eq[2].state = C::makePeakFilter (sr, 1000.0f, 0.8f, g[2]);
    *eq[3].state = C::makePeakFilter (sr, 3500.0f, 0.8f, g[3]);
    *eq[4].state = C::makeHighShelf (sr, juce::jmin (9000.0f, (float) sr * 0.4f), 0.707f, g[4]);
}

void LoboProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    double bpm = 0.0, ppq = -1.0;
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
            {
            bpm = position->getBpm().orFallback (0.0);
            if (position->getIsPlaying()) ppq = position->getPpqPosition().orFallback (-1.0);
        }

    for (int start = 0; start < buffer.getNumSamples(); start += 64) // small chunks: smooth EQ and drive
    {
        const int n = juce::jmin (64, maxBlock, buffer.getNumSamples() - start);
        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, n);
        processChunk (chunk, n, bpm, ppq >= 0.0 ? ppq + start * (bpm / 60.0) / sr : -1.0);
        if (maxBlock < 64) start -= 64 - n; // host block smaller than a chunk
    }

    const int last = buffer.getNumChannels() - 1;
    levelL = buffer.getRMSLevel (0, 0, buffer.getNumSamples());
    levelR = buffer.getRMSLevel (juce::jmin (1, last), 0, buffer.getNumSamples());
}

void LoboProcessor::processChunk (juce::AudioBuffer<float>& buffer, int n, double bpm, double ppq)
{
    auto value = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const float magnitude = value (params::magnitude);

    // Latency-compensated copy of the input, for Mix and Bypass.
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < n; ++i)
        {
            dryDelay.pushSample (c, buffer.getSample (c, i));
            dry.setSample (c, i, dryDelay.popSample (c, (float) getLatencySamples()));
        }

    inGain.setTargetValue (juce::Decibels::decibelsToGain (value (params::inGain)));
    inGain.applyGain (buffer, n);

    const auto order = chain.get();
    if (order != lastOrder) { lastOrder = order; orderFade.setCurrentAndTargetValue (0.0f); orderFade.setTargetValue (1.0f); }

    for (int module : order)
        switch (module)
        {
            case Chain::noise:    noise.process (buffer, dry, n, magnitude); break;
            case Chain::wobble:   wobble.process (buffer, n, magnitude, bpm); break;
            case Chain::distort:  distort.process (buffer, n, magnitude); break;
            case Chain::digital:  digital.process (buffer, n, magnitude); break;
            case Chain::space:    space.process (buffer, n, magnitude); break;
            case Chain::magnetic: magnetic.process (buffer, n, magnitude); break;
            case Chain::reverse:  reverse.process (buffer, n, magnitude, bpm); break;
            case Chain::chorus:   chorus.process (buffer, n, magnitude, bpm); break;
            case Chain::tremolo:  tremolo.process (buffer, n, magnitude, bpm, ppq); break;
            case Chain::echo:     echo.process (buffer, n, bpm); break;
            default: break;
        }
    orderFade.applyGain (buffer, n); // avoids a click while modules are being moved

    updateEq (n);
    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    for (auto& f : eq) f.process (context);

    mixSmooth.setTargetValue (value (params::masterMix));
    widthSmooth.setTargetValue (value (params::width));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (value (params::outGain)));
    bypassSmooth.setTargetValue (value (params::bypass));

    for (int i = 0; i < n; ++i)
    {
        const float m = mixSmooth.getNextValue(), w = widthSmooth.getNextValue(),
                    g = outGain.getNextValue(), b = bypassSmooth.getNextValue();
        std::array<float, 2> out {};
        for (int c = 0; c < channels; ++c)
            out[(size_t) c] = dry.getSample (c, i) + (buffer.getSample (c, i) - dry.getSample (c, i)) * m;
        if (channels == 2)
        {
            const float mid = 0.5f * (out[0] + out[1]), side = 0.5f * (out[0] - out[1]) * w;
            out = { mid + side, mid - side };
        }
        for (int c = 0; c < channels; ++c)
            buffer.setSample (c, i, out[(size_t) c] * g * (1.0f - b) + dry.getSample (c, i) * b);
    }
}

void LoboProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, data);
}

void LoboProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            chain.sync();
            presets.clearModified();
        }
}

juce::AudioProcessorEditor* LoboProcessor::createEditor() { return new LoboEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LoboProcessor(); }
