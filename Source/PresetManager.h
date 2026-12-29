#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Chain.h"

class PresetManager : private juce::AudioProcessorParameter::Listener
{
public:
    using State = juce::AudioProcessorValueTreeState;
    struct Preset { juce::String name, category; std::vector<std::pair<const char*, float>> values; juce::File file; const char* order = nullptr; };

    PresetManager (State& s, Chain& c) : state (s), chain (c)
    {
        for (auto* p : state.processor.getParameters()) p->addListener (this);
        rescan();
    }
    ~PresetManager() override { for (auto* p : state.processor.getParameters()) p->removeListener (this); }

    static juce::File folder()
    {
        auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("LOBO Tone Designer").getChildFile ("Presets");
        f.createDirectory();
        return f;
    }

    void rescan()
    {
        bank = factory();
        auto files = folder().findChildFiles (juce::File::findFiles, false, "*.xml");
        files.sort();
        for (auto& f : files) bank.push_back ({ f.getFileNameWithoutExtension(), "User", {}, f });
        favourites.clear();
        favourites.addLines (folder().getSiblingFile ("favourites.txt").loadFileAsString());
        favourites.removeEmptyStrings();
    }

    const std::vector<Preset>& presets() const { return bank; }
    juce::String currentName() const { return state.state.getProperty ("presetName", "Init").toString(); }
    bool isModified() const { return modified.load(); }
    void clearModified() { modified = false; }
    void setModified() { modified = true; }
    bool isFavourite (const juce::String& n) const { return favourites.contains (n); }
    bool currentIsUser() const { const int i = currentIndex(); return i >= 0 && bank[(size_t) i].file != juce::File(); }

    int currentIndex() const
    {
        for (size_t i = 0; i < bank.size(); ++i)
            if (bank[i].name == currentName()) return (int) i;
        return -1;
    }

    void toggleFavourite()
    {
        if (isFavourite (currentName())) favourites.removeString (currentName()); else favourites.add (currentName());
        folder().getSiblingFile ("favourites.txt").replaceWithText (favourites.joinIntoString ("\n"));
    }

    void load (int index)
    {
        if (! juce::isPositiveAndBelow (index, (int) bank.size())) return;
        const auto preset = bank[(size_t) index];
        std::unique_ptr<juce::XmlElement> xml;
        if (preset.file != juce::File())
        {
            xml = juce::XmlDocument::parse (preset.file);
            if (xml == nullptr) return;
        }

        for (auto* p : state.processor.getParameters())
        {
            auto* r = dynamic_cast<juce::RangedAudioParameter*> (p);
            if (r == nullptr || keep (r->paramID)) continue;
            float v = r->getDefaultValue();
            if (xml != nullptr)
            {
                if (auto* e = xml->getChildByAttribute ("id", r->paramID))
                    v = r->convertTo0to1 ((float) e->getDoubleAttribute ("value"));
            }
            else
                for (auto& [id, value] : preset.values)
                    if (r->paramID == id) v = r->convertTo0to1 (value);

            r->beginChangeGesture(); r->setValueNotifyingHost (v); r->endChangeGesture();
        }
        chain.load (xml != nullptr ? xml->getStringAttribute ("order") : juce::String (preset.order != nullptr ? preset.order : ""));
        state.state.setProperty ("presetName", preset.name, nullptr);
        modified = false;
    }

    void step (int delta)
    {
        const int n = (int) bank.size(), i = currentIndex();
        load (i < 0 ? 0 : (i + delta + n) % n);
    }

    // Never overwrites an existing file.
    void save (const juce::String& wanted)
    {
        auto name = juce::File::createLegalFileName (wanted.trim());
        if (name.isEmpty()) name = "My Preset";
        auto file = folder().getChildFile (name + ".xml");
        if (file.exists()) file = folder().getNonexistentChildFile (name, ".xml");
        if (auto xml = state.copyState().createXml())
            if (xml->writeTo (file))
            {
                rescan();
                state.state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
                modified = false;
            }
    }

    void deleteCurrent()
    {
        if (! currentIsUser()) return;
        bank[(size_t) currentIndex()].file.moveToTrash();
        rescan();
        modified = true;
    }

private:
    static bool keep (const juce::String& id) // performance settings survive preset changes
    {
        return id == params::bypass || id == params::inGain || id == params::outGain || id == params::oversample || id == params::hq;
    }
    void parameterValueChanged (int index, float) override
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (state.processor.getParameters()[index]))
            if (! keep (p->paramID)) modified = true;
    }
    void parameterGestureChanged (int, bool) override {}

    static std::vector<Preset> factory()
    {
        using namespace params;
        return {
          { "Init", "Basic", {}, {} },
          { "Vintage Cassette", "Tape", { { noiseType, 3 }, { wobbleAmount, 0.4f }, { distortType, 1 }, { magneticType, 1 }, { magneticWarmth, 0.55f }, { magneticDropouts, 0.15f }, { spaceMix, 0.08f }, { digitalMix, 0.15f } }, {} },
          { "Warm Reel", "Tape", { { noiseType, 2 }, { noiseAmount, 0.2f }, { wobbleAmount, 0.2f }, { distortType, 1 }, { distortDrive, 0.3f }, { magneticType, 2 }, { magneticSaturation, 0.55f }, { digitalOn, 0 }, { spaceOn, 0 }, { toneBass, 1.5f } }, {} },
          { "Stretched Tape", "Tape", { { wobbleAmount, 0.75f }, { wobbleDepth, 0.8f }, { wobbleRate, 0.8f }, { wobbleStereo, 1 }, { magneticDropouts, 0.45f }, { magneticWarmth, 0.6f } }, {} },
          { "Old VHS", "Tape", { { noiseType, 4 }, { wobbleAmount, 0.5f }, { magneticType, 3 }, { magneticWarmth, 0.7f }, { magneticDropouts, 0.3f }, { toneTreble, -3.0f } }, {} },
          { "Worn Vinyl", "Vinyl", { { noiseAmount, 0.5f }, { noiseMix, 0.65f }, { wobbleType, 1 }, { wobbleRate, 0.55f }, { distortDrive, 0.18f }, { digitalOn, 0 }, { spaceOn, 0 }, { toneBass, -1.5f }, { toneTreble, -2.5f } }, {} },
          { "Dusty Vinyl", "Vinyl", { { noiseType, 1 }, { noiseAmount, 0.55f }, { wobbleType, 1 }, { wobbleAmount, 0.45f }, { digitalBits, 0 }, { digitalRate, 0.3f }, { digitalMix, 0.6f }, { magneticWarmth, 0.65f } }, {} },
          { "8-Bit Dream", "Digital", { { noiseOn, 0 }, { digitalBits, 1 }, { digitalCrush, 0.3f }, { digitalRate, 0.45f }, { digitalMix, 0.8f }, { spaceType, 1 } }, {} },
          { "Crushed", "Digital", { { distortType, 3 }, { distortDrive, 0.45f }, { digitalBits, 3 }, { digitalRate, 0.5f }, { digitalMix, 0.75f } }, {} },
          { "Ghost Plate", "Space", { { noiseType, 5 }, { spaceSize, 0.6f }, { spaceDecay, 0.65f }, { spaceMix, 0.45f }, { width, 1.3f } }, {} },
          { "Distant Hall", "Space", { { spaceType, 2 }, { spaceSize, 0.8f }, { spaceDecay, 0.75f }, { spaceMix, 0.5f }, { toneHighMid, -3.0f }, { width, 1.4f } }, {} },
          { "Spring Box", "Space", { { spaceType, 3 }, { spaceDecay, 0.5f }, { spaceMix, 0.4f }, { distortType, 2 }, { distortDrive, 0.35f } }, {} },
          { "Reverse Dreams", "Creative", { { revOn, 1 }, { revDiv, 3 }, { revMix, 0.55f }, { revFeedback, 0.3f }, { spaceType, 7 }, { spaceMix, 0.4f }, { noiseOn, 0 } }, {} },
          { "Wide Chorus Tape", "Creative", { { choOn, 1 }, { choMode, 1 }, { choWidth, 1.6f }, { magneticType, 1 } }, {} },
          { "Trance Gate", "Creative", { { treOn, 1 }, { treMode, 2 }, { treDiv, 4 }, { trePattern, 2 }, { echoOn, 1 }, { echoType, 1 } }, {} },
          { "Vibey Keys", "Creative", { { treOn, 1 }, { treMode, 1 }, { treSync, 0 }, { treRate, 4.2f }, { choOn, 1 }, { choMode, 2 } }, {} },
        };
    }

    State& state;
    Chain& chain;
    std::vector<Preset> bank;
    juce::StringArray favourites;
    std::atomic<bool> modified { false };
};
