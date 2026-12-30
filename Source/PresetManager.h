#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Chain.h"

class PresetManager : private juce::AudioProcessorParameter::Listener
{
public:
    using State = juce::AudioProcessorValueTreeState;
    struct Preset
    {
        Preset (const char* n, const char* c, std::vector<std::pair<const char*, float>> v, juce::File f, const char* o = nullptr)
            : name (juce::String::fromUTF8 (n)), category (juce::String::fromUTF8 (c)), values (std::move (v)), file (f), order (o) {}
        Preset (const juce::String& n, juce::File f) : name (n), category ("User"), file (f) {}
        juce::String name, category; std::vector<std::pair<const char*, float>> values; juce::File file; const char* order = nullptr;
    };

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
        for (auto& f : files) bank.emplace_back (f.getFileNameWithoutExtension(), f);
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

    static juce::StringArray vibes() { return { "Lo-Fi", juce::String::fromUTF8 ("Cálido"), "Espacial", juce::String::fromUTF8 ("Rítmico"), juce::String::fromUTF8 ("Caótico") }; }

    // A new chain inside musical limits, one style at a time.
    void generate (int vibe)
    {
        using namespace params;
        load (0);
        auto& r = juce::Random::getSystemRandom();
        auto set = [this] (const char* id, float value)
        {
            if (auto* p = state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture(); }
        };
        auto range = [&r] (float a, float b) { return a + (b - a) * r.nextFloat(); };
        auto pick = [&r] (std::initializer_list<int> list) { return (float) *(list.begin() + r.nextInt ((int) list.size())); };

        if (vibe == 0)
        {
            set (noiseType, pick ({ 0, 1, 3, 4, 10 })); set (noiseAmount, range (.25f, .55f)); set (wobbleType, pick ({ 0, 1, 3 })); set (wobbleAmount, range (.2f, .5f));
            set (distortType, pick ({ 0, 1, 11 })); set (digitalType, pick ({ 0, 3, 4 })); set (digitalRate, range (.1f, .4f)); set (digitalMix, range (.3f, .7f));
            set (magneticType, pick ({ 1, 3, 5, 6 })); set (magneticWarmth, range (.4f, .75f)); set (spaceType, pick ({ 1, 4, 12 })); set (spaceMix, range (.08f, .25f));
        }
        else if (vibe == 1)
        {
            set (noiseType, pick ({ 0, 2 })); set (noiseAmount, range (.1f, .25f)); set (wobbleAmount, range (.1f, .25f)); set (digitalOn, 0);
            set (distortType, pick ({ 0, 4, 7, 11 })); set (distortDrive, range (.2f, .45f)); set (magneticType, pick ({ 0, 2, 6 })); set (magneticSaturation, range (.35f, .65f));
            set (spaceType, pick ({ 0, 4, 14 })); set (spaceMix, range (.1f, .25f)); set (toneBass, range (0, 2)); set (toneTreble, range (-2, 1));
        }
        else if (vibe == 2)
        {
            set (noiseOn, 0); set (digitalOn, 0); set (choOn, 1); set (choMode, pick ({ 1, 2, 6, 8 })); set (choMix, range (.25f, .55f));
            set (echoOn, 1); set (echoType, pick ({ 1, 2, 7, 9 })); set (echoMix, range (.15f, .4f)); set (echoFeedback, range (.3f, .65f)); set (echoPing, range (0, .8f));
            set (spaceType, pick ({ 2, 6, 7, 10 })); set (spaceMix, range (.3f, .55f)); set (spaceDecay, range (.55f, .85f)); set (width, range (1.1f, 1.6f));
        }
        else if (vibe == 3)
        {
            set (noiseOn, 0); set (treOn, 1); set (treMode, pick ({ 2, 5, 7, 8 })); set (treDiv, pick ({ 2, 4 })); set (trePattern, (float) r.nextInt (14));
            set (treDepth, range (.6f, 1.0f)); set (echoOn, 1); set (echoType, pick ({ 0, 1, 6 })); set (echoMix, range (.15f, .35f));
            set (distortType, pick ({ 1, 4, 5 })); set (spaceMix, range (.05f, .2f));
        }
        else
        {
            set (noiseType, (float) r.nextInt (14)); set (noiseAmount, range (.1f, .4f)); set (wobbleType, pick ({ 4, 6, 7 })); set (wobbleAmount, range (.3f, .7f));
            set (distortType, (float) r.nextInt (12)); set (distortDrive, range (.2f, .6f)); set (digitalType, (float) r.nextInt (9)); set (digitalMix, range (.2f, .7f));
            set (revOn, 1); set (revMode, (float) r.nextInt (10)); set (revMix, range (.25f, .7f)); set (revChance, range (.3f, .8f));
            set (magneticType, (float) r.nextInt (10)); set (magneticDropouts, range (0, .5f)); set (spaceType, (float) r.nextInt (15)); set (spaceMix, range (.1f, .4f));
        }
        state.state.setProperty ("presetName", "Idea " + vibes()[vibe], nullptr);
        modified = true;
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
          { "Voz Cálida", "Voz", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { digitalOn, 0.0f }, { distortType, 11.0f }, { distortDrive, 0.2f }, { magneticType, 2.0f }, { magneticWarmth, 0.35f }, { spaceType, 14.0f }, { spaceSize, 0.45f }, { spaceMix, 0.18f }, { spacePre, 30.0f }, { toneHighMid, 1.5f } }, {} },
          { "Voz de Radio Antigua", "Voz", { { noiseOn, 1.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { magneticType, 9.0f }, { magneticSaturation, 0.6f }, { noiseType, 7.0f }, { noiseAmount, 0.3f } }, {} },
          { "Voz Doblada", "Voz", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 1.0f }, { magneticOn, 0.0f }, { choOn, 1.0f }, { choMode, 8.0f }, { choMix, 0.6f }, { choWidth, 1.6f }, { spaceMix, 0.12f } }, {} },
          { "Voz Slapback", "Voz", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { echoOn, 1.0f }, { echoType, 3.0f }, { echoMix, 0.35f }, { echoFeedback, 0.2f } }, {} },
          { "Voz Fantasma", "Voz", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 1.0f }, { magneticOn, 0.0f }, { revOn, 1.0f }, { revMode, 1.0f }, { revDiv, 3.0f }, { revMix, 0.4f }, { spaceType, 7.0f }, { spaceMix, 0.5f }, { spaceDecay, 0.7f } }, {} },
          { "Voz Teléfono", "Voz", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 1.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { digitalType, 6.0f }, { digitalMix, 1.0f }, { digitalRate, 0.3f }, { distortType, 5.0f }, { distortDrive, 0.3f } }, {} },
          { "Guitarra Surf", "Guitarra", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { digitalOn, 0.0f }, { distortType, 0.0f }, { distortDrive, 0.2f }, { spaceType, 3.0f }, { spaceMix, 0.4f }, { spaceDecay, 0.55f }, { treOn, 1.0f }, { treSync, 0.0f }, { treRate, 5.5f }, { treDepth, 0.55f } }, {} },
          { "Guitarra Vintage", "Guitarra", { { noiseType, 2.0f }, { noiseAmount, 0.15f }, { wobbleAmount, 0.2f }, { distortType, 7.0f }, { distortDrive, 0.35f }, { digitalOn, 0.0f }, { magneticType, 0.0f }, { spaceType, 1.0f }, { spaceMix, 0.15f } }, {} },
          { "Guitarra Dream", "Guitarra", { { distortDrive, 0.1f }, { noiseOn, 0.0f }, { digitalOn, 0.0f }, { choOn, 1.0f }, { choMode, 6.0f }, { choMix, 0.55f }, { echoOn, 1.0f }, { echoType, 2.0f }, { echoMix, 0.25f }, { spaceType, 2.0f }, { spaceMix, 0.35f } }, {} },
          { "Guitarra Vibe 60s", "Guitarra", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 1.0f }, { magneticOn, 0.0f }, { treOn, 1.0f }, { treMode, 1.0f }, { treSync, 0.0f }, { treRate, 3.6f }, { treDepth, 0.8f }, { distortDrive, 0.3f }, { spaceType, 3.0f }, { spaceMix, 0.2f } }, {} },
          { "Guitarra Fuzz Octava", "Guitarra", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 1.0f }, { magneticOn, 1.0f }, { distortType, 10.0f }, { distortDrive, 0.55f }, { distortTone, 0.4f }, { spaceType, 1.0f }, { spaceMix, 0.12f } }, {} },
          { "Guitarra Jet", "Guitarra", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { choOn, 1.0f }, { choMode, 5.0f }, { choRate, 0.25f }, { choMix, 0.6f }, { distortType, 1.0f }, { distortDrive, 0.3f } }, {} },
          { "Piano Lo-Fi", "Piano y Teclas", { { noiseType, 1.0f }, { noiseAmount, 0.35f }, { wobbleType, 3.0f }, { wobbleAmount, 0.3f }, { distortDrive, 0.15f }, { digitalType, 3.0f }, { digitalRate, 0.2f }, { digitalMix, 0.45f }, { magneticWarmth, 0.6f }, { spaceType, 1.0f }, { spaceMix, 0.18f } }, {} },
          { "Piano de Cinta", "Piano y Teclas", { { noiseType, 2.0f }, { wobbleType, 1.0f }, { wobbleAmount, 0.35f }, { digitalOn, 0.0f }, { distortType, 1.0f }, { magneticType, 6.0f }, { magneticWarmth, 0.45f }, { spaceMix, 0.15f } }, {} },
          { "Rhodes Vibrante", "Piano y Teclas", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { treOn, 1.0f }, { treMode, 3.0f }, { treSync, 0.0f }, { treRate, 4.5f }, { treDepth, 0.6f }, { choOn, 1.0f }, { choMode, 2.0f }, { choMix, 0.4f }, { distortDrive, 0.2f } }, {} },
          { "Teclas 80s", "Piano y Teclas", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalType, 4.0f }, { digitalMix, 0.5f }, { choOn, 1.0f }, { choMode, 7.0f }, { choMix, 0.5f }, { spaceType, 8.0f }, { spaceMix, 0.3f }, { magneticOn, 0.0f } }, {} },
          { "Caja de Música Rota", "Piano y Teclas", { { noiseType, 10.0f }, { noiseAmount, 0.3f }, { wobbleType, 4.0f }, { wobbleAmount, 0.55f }, { magneticType, 7.0f }, { magneticDropouts, 0.4f }, { spaceType, 9.0f }, { spaceMix, 0.25f } }, {} },
          { "Batería SP-12", "Batería", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 1.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { digitalType, 3.0f }, { digitalRate, 0.15f }, { digitalMix, 1.0f }, { distortType, 5.0f }, { distortDrive, 0.3f }, { toneBass, 2.0f } }, {} },
          { "Batería MPC Crujiente", "Batería", { { noiseOn, 1.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 1.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { digitalType, 4.0f }, { digitalRate, 0.2f }, { digitalMix, 0.9f }, { distortType, 4.0f }, { distortDrive, 0.35f }, { noiseAmount, 0.2f }, { noiseGate, 1.0f } }, {} },
          { "Batería a Cinta", "Batería", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { magneticType, 2.0f }, { magneticSaturation, 0.65f }, { distortType, 1.0f }, { distortDrive, 0.25f }, { toneBass, 1.5f } }, {} },
          { "Batería Gated 80s", "Batería", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 1.0f }, { magneticOn, 0.0f }, { spaceType, 13.0f }, { spaceSize, 0.7f }, { spaceDecay, 0.7f }, { spaceMix, 0.5f } }, {} },
          { "Batería Rota", "Batería", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 1.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { distortType, 8.0f }, { distortDrive, 0.55f }, { distortMix, 0.7f }, { digitalBits, 2.0f }, { digitalMix, 0.5f }, { magneticType, 7.0f } }, {} },
          { "Batería Stutter", "Batería", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { revOn, 1.0f }, { revMode, 4.0f }, { revDiv, 1.0f }, { revMix, 0.5f }, { revChance, 0.4f } }, {} },
          { "Bajo Gordo", "Bajo", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { distortType, 4.0f }, { distortDrive, 0.35f }, { magneticWarmth, 0.5f }, { toneBass, 2.5f }, { width, 0.6f } }, {} },
          { "Bajo con Mugre", "Bajo", { { noiseOn, 1.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { distortType, 7.0f }, { distortDrive, 0.5f }, { distortLo, 200.0f }, { noiseType, 2.0f }, { noiseAmount, 0.1f }, { noiseGate, 1.0f } }, {} },
          { "Bajo Chorus 80s", "Bajo", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { choOn, 1.0f }, { choMode, 2.0f }, { choMix, 0.45f }, { distortDrive, 0.15f } }, {} },
          { "Bajo Sidechain", "Bajo", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { treOn, 1.0f }, { treMode, 2.0f }, { treDiv, 4.0f }, { trePattern, 8.0f }, { treDepth, 0.65f }, { treSmooth, 0.8f }, { distortType, 11.0f } }, {} },
          { "Pad Océano", "Pads y Synth", { { noiseType, 12.0f }, { noiseAmount, 0.35f }, { wobbleAmount, 0.3f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { choOn, 1.0f }, { choMode, 1.0f }, { choWidth, 1.7f }, { spaceType, 7.0f }, { spaceMix, 0.55f }, { spaceDecay, 0.8f }, { width, 1.4f } }, {} },
          { "Pad en Reversa", "Pads y Synth", { { distortOn, 0.0f }, { digitalOn, 0.0f }, { revOn, 1.0f }, { revMode, 5.0f }, { revDiv, 3.0f }, { revMix, 0.45f }, { revFeedback, 0.35f }, { spaceType, 2.0f }, { spaceMix, 0.4f } }, {} },
          { "Synth Analógico", "Pads y Synth", { { noiseOn, 0.0f }, { wobbleAmount, 0.2f }, { wobbleDrift, 0.7f }, { distortType, 0.0f }, { distortDrive, 0.35f }, { digitalOn, 0.0f }, { magneticType, 0.0f }, { echoOn, 1.0f }, { echoType, 1.0f }, { echoMix, 0.2f } }, {} },
          { "Arpegio Espacial", "Pads y Synth", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { digitalOn, 0.0f }, { echoOn, 1.0f }, { echoType, 9.0f }, { echoMix, 0.35f }, { echoFeedback, 0.5f }, { echoPing, 0.8f }, { spaceType, 6.0f }, { spaceMix, 0.25f } }, {} },
          { "Coro Submarino", "Pads y Synth", { { noiseOn, 0.0f }, { digitalOn, 0.0f }, { wobbleType, 7.0f }, { wobbleAmount, 0.4f }, { choOn, 1.0f }, { choMode, 4.0f }, { choMix, 0.4f }, { magneticWarmth, 0.8f }, { spaceMix, 0.35f } }, {} },
          { "Sample de Soul 70", "Melodías y Loops", { { noiseType, 0.0f }, { noiseAmount, 0.45f }, { wobbleType, 3.0f }, { wobbleAmount, 0.25f }, { distortType, 1.0f }, { digitalOn, 0.0f }, { magneticType, 6.0f }, { spaceType, 4.0f }, { spaceMix, 0.2f } }, {} },
          { "RnB Ondulado", "Melodías y Loops", { { noiseType, 3.0f }, { wobbleAmount, 0.55f }, { wobbleStereo, 1.0f }, { distortDrive, 0.15f }, { digitalOn, 0.0f }, { choOn, 1.0f }, { choMix, 0.35f }, { spaceMix, 0.28f } }, {} },
          { "Trap Oscuro", "Melodías y Loops", { { noiseType, 4.0f }, { wobbleType, 7.0f }, { wobbleAmount, 0.25f }, { digitalType, 5.0f }, { digitalMix, 0.25f }, { magneticWarmth, 0.75f }, { toneTreble, -4.0f }, { echoOn, 1.0f }, { echoType, 6.0f }, { echoMix, 0.2f } }, {} },
          { "Memphis 90", "Melodías y Loops", { { noiseType, 3.0f }, { noiseAmount, 0.55f }, { digitalType, 4.0f }, { digitalRate, 0.35f }, { digitalMix, 0.7f }, { distortType, 5.0f }, { distortDrive, 0.4f }, { magneticType, 7.0f }, { magneticDropouts, 0.25f } }, {} },
          { "Loop Volteado", "Melodías y Loops", { { revOn, 1.0f }, { revMode, 0.0f }, { revDiv, 2.0f }, { revMix, 1.0f }, { spaceMix, 0.25f } }, {} },
          { "Textura de Fondo", "Melodías y Loops", { { noiseType, 6.0f }, { noiseAmount, 0.5f }, { noiseMix, 0.7f }, { wobbleAmount, 0.2f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { magneticOn, 0.0f }, { spaceOn, 0.0f } }, {} },
          { "Tape Stop", "Efectos", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 1.0f }, { revOn, 1.0f }, { revMode, 7.0f }, { revDiv, 2.0f }, { revMix, 1.0f } }, {} },
          { "Glitch", "Efectos", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 1.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { revOn, 1.0f }, { revMode, 9.0f }, { revDiv, 1.0f }, { revMix, 0.8f }, { revChance, 0.6f }, { digitalType, 8.0f }, { digitalMix, 0.4f } }, {} },
          { "Robot", "Efectos", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 1.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { digitalType, 7.0f }, { digitalRate, 0.45f }, { digitalMix, 0.8f }, { echoOn, 1.0f }, { echoType, 8.0f }, { echoMix, 0.2f } }, {} },
          { "Gate Saturado", "Efectos", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 1.0f }, { digitalOn, 0.0f }, { spaceOn, 0.0f }, { magneticOn, 0.0f }, { treOn, 1.0f }, { treMode, 2.0f }, { treDiv, 4.0f }, { trePattern, 10.0f }, { treDepth, 1.0f }, { distortType, 3.0f }, { distortDrive, 0.4f } }, {} },
          { "Dub Infinito", "Efectos", { { noiseOn, 0.0f }, { wobbleOn, 0.0f }, { distortOn, 0.0f }, { digitalOn, 0.0f }, { spaceOn, 1.0f }, { magneticOn, 0.0f }, { echoOn, 1.0f }, { echoType, 6.0f }, { echoMix, 0.5f }, { echoFeedback, 0.85f }, { echoPing, 0.6f }, { spaceType, 3.0f }, { spaceMix, 0.2f } }, {} },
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
