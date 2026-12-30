#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Chain.h"
#include "Presets.h"

class PresetManager : private juce::AudioProcessorParameter::Listener
{
public:
    using State = juce::AudioProcessorValueTreeState;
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
        bank = factoryPresets();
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
        chain.load (xml != nullptr ? xml->getStringAttribute ("order") : preset.order);
        state.state.setProperty ("presetName", preset.name, nullptr);
        modified = false;
    }

    void step (int delta)
    {
        const int n = (int) bank.size(), i = currentIndex();
        load (i < 0 ? 0 : (i + delta + n) % n);
    }

    // ---- Idea generator ------------------------------------------------------
    static juce::StringArray vibes()
    {
        juce::StringArray names;
        for (auto& v : styles()) names.add (juce::String::fromUTF8 (v.name));
        return names;
    }

    // Builds a new chain: which modules, in which order, their types and settings.
    void generate (int style, juce::int64 seed = 0)
    {
        using namespace params;
        const auto all = styles();
        if (seed == 0) seed = juce::Random::getSystemRandom().nextInt64();
        juce::Random r (seed);
        const auto& s = all[(size_t) juce::jlimit (0, (int) all.size() - 1, style)];
        load (0);

        auto set = [this] (const char* id, float value)
        {
            if (auto* p = state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture(); }
        };
        auto range = [&r] (float a, float b) { return a + (b - a) * r.nextFloat(); };
        auto pick = [&r] (const std::vector<int>& list) { return (float) list[(size_t) r.nextInt ((int) list.size())]; };
        auto chance = [&r] (float p) { return r.nextFloat() < p; };

        const char* switches[] = { noiseOn, wobbleOn, distortOn, digitalOn, spaceOn, magneticOn, revOn, choOn, treOn, echoOn };
        for (auto* id : switches) set (id, 0);

        // Two or three signature modules plus some extras, in a random order.
        std::vector<int> used = s.core, extras = s.extra;
        const int howMany = 1 + r.nextInt (3);
        for (int i = 0; i < howMany && ! extras.empty(); ++i)
        {
            const int k = r.nextInt ((int) extras.size());
            used.push_back (extras[(size_t) k]);
            extras.erase (extras.begin() + k);
        }
        if (chance (0.2f)) used.push_back (Chain::noise);
        for (int i = (int) used.size() - 1; i > 0; --i) std::swap (used[(size_t) i], used[(size_t) r.nextInt (i + 1)]);

        for (int m : used)
        {
            set (switches[m], 1);
            switch (m)
            {
                case Chain::noise:    set (noiseType, (float) r.nextInt (14)); set (noiseAmount, range (0.04f, 0.15f)); break;
                case Chain::wobble:   set (wobbleType, pick (s.wobble)); set (wobbleAmount, range (0.2f, 0.65f)); set (wobbleDepth, range (0.4f, 0.85f));
                                      set (wobbleRate, range (0.3f, 1.8f)); set (wobbleStereo, chance (0.3f)); break;
                case Chain::distort:  set (distortType, pick (s.distort)); set (distortDrive, range (0.2f, 0.55f)); set (distortTone, range (0.3f, 0.75f));
                                      set (distortMix, range (0.5f, 1.0f)); break;
                case Chain::digital:  set (digitalType, pick (s.digital)); set (digitalCrush, range (0.0f, 0.4f)); set (digitalRate, range (0.1f, 0.45f));
                                      set (digitalMix, range (0.3f, 0.75f)); set (digitalBits, (float) r.nextInt (2)); break;
                case Chain::space:    set (spaceType, pick (s.space)); set (spaceSize, range (0.3f, 0.9f)); set (spaceDecay, range (0.3f, 0.8f));
                                      set (spaceMix, range (0.15f, 0.5f)); set (spacePre, range (0.0f, 60.0f)); set (spaceVintage, range (0.0f, 0.6f)); break;
                case Chain::magnetic: set (magneticType, pick (s.magnetic)); set (magneticSaturation, range (0.3f, 0.75f));
                                      set (magneticWarmth, range (0.2f, 0.7f)); set (magneticDropouts, chance (0.35f) ? range (0.1f, 0.35f) : 0.0f); break;
                case Chain::reverse:  set (revMode, pick (s.reverse)); set (revDiv, (float) (1 + r.nextInt (3))); set (revMix, range (0.35f, 0.75f));
                                      set (revFeedback, range (0.0f, 0.4f)); set (revChance, range (0.5f, 1.0f)); break;
                case Chain::chorus:   set (choMode, pick (s.chorus)); set (choRate, range (0.15f, 2.0f)); set (choDepth, range (0.3f, 0.85f));
                                      set (choMix, range (0.3f, 0.65f)); set (choWidth, range (1.0f, 1.8f)); break;
                case Chain::tremolo:  set (treMode, pick (s.tremolo)); set (treSync, 1); set (treDiv, (float) (1 + r.nextInt (4)));
                                      set (treDepth, range (0.5f, 1.0f)); set (trePattern, (float) r.nextInt (14)); break;
                case Chain::echo:     set (echoType, pick (s.echo)); set (echoTime, range (0.15f, 0.65f)); set (echoFeedback, range (0.2f, 0.6f));
                                      set (echoMix, range (0.18f, 0.42f)); set (echoPing, chance (0.5f) ? range (0.3f, 0.9f) : 0.0f);
                                      set (echoDotL, chance (0.5f)); set (echoDotR, chance (0.5f)); break;
                default: break;
            }
        }
        set (toneBass, range (s.bass - 1.5f, s.bass + 1.5f));
        set (toneTreble, range (s.treble - 1.5f, s.treble + 1.5f));

        Chain::Order order = Chain::defaults();
        size_t at = 0;
        for (int m : used) order[at++] = m;
        for (int m : Chain::defaults()) if (std::find (used.begin(), used.end(), m) == used.end()) order[at++] = m;
        chain.set (order);

        state.state.setProperty ("presetName", juce::String::fromUTF8 (s.name) + " #" + juce::String (1000 + (int) (std::abs (seed) % 9000)), nullptr);
        modified = true;
    }

    struct Style
    {
        const char* name;
        std::vector<int> core, extra, wobble, distort, digital, space, magnetic, reverse, chorus, tremolo, echo;
        float bass, treble;
    };
    static std::vector<Style> styles()
    {
        enum { W = Chain::wobble, D = Chain::distort, G = Chain::digital, S = Chain::space, M = Chain::magnetic,
               R = Chain::reverse, C = Chain::chorus, T = Chain::tremolo, E = Chain::echo };
        // name, core, extra, then allowed types: wobble, distort, digital, space, magnetic, reverse, chorus, tremolo, echo
        return {
            { "Aged",          { W, M }, { S, D, E },    { 1, 3, 4 }, { 1, 5, 7 },     { 2, 4 },       { 1, 4, 8 },     { 4, 5, 6, 8, 9 }, { 0, 3 },    { 8 },       { 6 },          { 2, 6, 7, 11 }, 0.0f, -3.0f },
            { "Textured",      { R, G }, { S, E, C },    { 4, 7 },    { 3, 9, 10 },    { 1, 7, 8 },    { 7, 10, 11 },   { 3, 7 },          { 5, 9 },    { 1, 4 },    { 4, 8 },       { 4, 8, 9 },     0.0f, 0.0f },
            { "Warm",          { D, M }, { S, C, E },    { 1 },       { 0, 4, 7, 11 }, { 2 },          { 0, 4, 12, 14 },{ 0, 2, 6 },       { 0 },       { 2, 6 },    { 0, 6 },       { 1, 2 },        2.0f, -1.5f },
            { "Filtered",      { E, M }, { T, C, S },    { 1 },       { 5, 8 },        { 6, 2 },       { 1, 10 },       { 5, 9 },          { 0 },       { 4, 5 },    { 1 },          { 1, 10 },       -5.0f, -6.0f },
            { "Analog",        { D, C }, { E, S, T, M }, { 0, 6 },    { 0, 4, 6, 7 },  { 4 },          { 0, 3 },        { 0, 2 },          { 0 },       { 0, 6, 7 }, { 0, 1, 6 },    { 1, 7, 8 },     1.0f, 0.0f },
            { "Tape",          { M, W }, { E, S, D, R }, { 0, 4 },    { 1, 11 },       { 2 },          { 1, 4, 8 },     { 0, 1, 2, 3, 6 }, { 3, 7 },    { 8 },       { 6 },          { 2, 9, 11 },    1.0f, -2.0f },
            { "Chorus Delay",  { C, E }, { S, D, M },    { 1, 5 },    { 0, 5, 11 },    { 4 },          { 0, 2, 13 },    { 0, 2 },          { 0 },       { 0, 1, 2, 4, 6, 7 }, { 0 }, { 0, 1, 2, 9 },  0.0f, 0.0f },
            { "Reverse",       { R, S }, { E, D, C, M }, { 1 },       { 1, 3 },        { 3 },          { 2, 6, 7 },     { 0, 1 },          { 0, 1, 2, 3, 4, 6 }, { 1, 8 }, { 0 },     { 0, 2, 9 },     -1.0f, 0.0f },
            { "Gate",          { T, S }, { D, E, C },    { 0 },       { 3, 5, 8 },     { 0, 3 },       { 2, 6, 7, 13 }, { 0 },             { 4 },       { 4, 1 },    { 2, 5, 7, 8 }, { 0, 1, 4 },     0.0f, 1.0f },
            { "Lo-Fi",         { G, M }, { W, D, S, E }, { 1, 3 },    { 1, 8 },        { 2, 3, 4, 5 }, { 1, 8, 9 },     { 1, 5, 7 },       { 4 },       { 8 },       { 5 },          { 5, 8, 11 },    1.0f, -4.0f },
            { "Ambient",       { S, E }, { C, R, T, W }, { 7 },       { 11 },          { 2 },          { 2, 6, 7, 10 }, { 0, 2 },          { 1, 5 },    { 1, 2, 8 }, { 4, 6 },       { 1, 9 },        0.0f, -1.0f },
            { "Chaos",         { R, T, G }, { W, D, E, C, S }, { 4, 6, 7 }, { 3, 9, 10 }, { 5, 7, 8 }, { 10, 11, 13 },  { 7, 9 },          { 4, 6, 9 }, { 4, 5 },    { 2, 8 },       { 3, 8, 10 },    0.0f, 0.0f } };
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

    State& state;
    Chain& chain;
    std::vector<Preset> bank;
    juce::StringArray favourites;
    std::atomic<bool> modified { false };
};
