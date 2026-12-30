#pragma once
#include "FxPanel.h"

namespace ui
{
// One of the nine module boxes. Drag it by its background to change the signal order.
// Coordinates are pixels of the 480 x 236 card artwork.
class ModuleCard : public juce::Component
{
public:
    static constexpr int w = 480, h = 236;
    static juce::Point<int> slot (int i) { return { std::array<int, 3> { 36, 528, 1020 }[(size_t) (i % 3)], 160 + (i / 3) * 240 }; }

    std::function<void (ModuleCard&)> onDragMove, onDrop, onOpen;
    const int module;

    ModuleCard (juce::AudioProcessorValueTreeState& state, int moduleIn, juce::Component* popupParentIn)
        : module (moduleIn), s (state), popupParent (popupParentIn)
    {
        using namespace params;
        setSize (w, h);
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        switch (module)
        {
            case Chain::noise:
                base (BinaryData::card_noise_png, BinaryData::card_noise_pngSize, noiseOn, noiseType, 146, 228);
                knob (noiseAmount, 132); knob (noiseTone, 312);
                fader (noiseMix, 425, 193, 105, false);
                break;
            case Chain::wobble:
                base (BinaryData::card_wobble_png, BinaryData::card_wobble_pngSize, wobbleOn, wobbleType, 172, 228);
                knob (wobbleAmount, 126); knob (wobbleDepth, 304);
                add (new Lamp (s, wobbleSync, 423, 124, false, { 398, 100, 50, 80 }), wobbleSync);
                break;
            case Chain::distort:
                base (BinaryData::card_distort_png, BinaryData::card_distort_pngSize, distortOn, distortType, 168, 228);
                knob (distortDrive, 112); knob (distortTone, 278);
                fader (distortMix, 418, 193, 105, false);
                break;
            case Chain::digital:
                base (BinaryData::card_digital_png, BinaryData::card_digital_pngSize, digitalOn, digitalType, 154, 228);
                knob (digitalCrush, 132); knob (digitalRate, 305);
                fader (digitalBits, 407, 104, 189, true);
                break;
            case Chain::space:
                base (BinaryData::card_space_png, BinaryData::card_space_pngSize, spaceOn, spaceType, 152, 234);
                knob (spaceSize, 95); knob (spaceDecay, 243); knob (spaceMix, 389);
                break;
            case Chain::magnetic:
                base (BinaryData::card_magnetic_png, BinaryData::card_magnetic_pngSize, magneticOn, magneticType, 171, 224);
                knob (magneticSaturation, 113); knob (magneticWarmth, 280);
                fader (magneticMix, 421, 193, 105, false);
                break;
            case Chain::chorus:
                base (BinaryData::card_chorus_png, BinaryData::card_chorus_pngSize, choOn, choMode, 128, 224);
                synced (choSync, choDiv, choRate, 100); knob (choDepth, 212); knob (choMix, 324);
                break;
            case Chain::tremolo:
                base (BinaryData::card_tremolo_png, BinaryData::card_tremolo_pngSize, treOn, treMode, 128, 224);
                synced (treSync, treDiv, treRate, 100); knob (treDepth, 212); knob (treMix, 324);
                break;
            default:
                base (BinaryData::card_reverse_png, BinaryData::card_reverse_pngSize, revOn, revMode, 128, 224);
                synced (revSync, revDiv, revTime, 100); knob (revFeedback, 212); knob (revMix, 324);
                break;
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.drawImageAt (art, 0, 0);
        if (dragging) { g.setColour (amber); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 8.0f, 4.0f); }
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        if (plate.contains (e.getPosition()))
            getProperties().set ("help", utf ("Clic: todas las opciones. Arrastra el cuadro para cambiar su lugar en la señal."));
        else
            getProperties().remove ("help");
    }
    void mouseDown (const juce::MouseEvent&) override { origin = getPosition(); dragging = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto moved = e.getEventRelativeTo (getParentComponent());
        if (! dragging && moved.getDistanceFromDragStart() < 10) return;
        if (! dragging) { dragging = true; juce::Desktop::getInstance().getAnimator().cancelAnimation (this, false); toFront (false); repaint(); }
        setTopLeftPosition (origin + moved.getOffsetFromDragStart());
        if (onDragMove) onDragMove (*this);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragging) { dragging = false; repaint(); if (onDrop) onDrop (*this); }
        else if (plate.contains (e.getPosition()) && onOpen) onOpen (*this);
    }
    bool isBeingDragged() const { return dragging; }

private:
    void add (juce::Component* c, const char* id)
    {
        c->getProperties().set ("help", helpFor (id));
        controls.add (c); addAndMakeVisible (c);
    }
    void base (const void* data, int size, const char* power, const char* type, int plateX, int selectorX)
    {
        art = juce::ImageCache::getFromMemory (data, size);
        plate = { plateX - 76, 10, 152, 42 };
        add (new Lamp (s, power, 38, 30, false), power);
        add (new Selector (s, type, selectorX, 73, 186), type);
    }
    Knob* knob (const char* id, int x)
    {
        auto* k = new Knob (s, id, x, 146, 30, popupParent);
        add (k, id);
        return k;
    }
    void fader (const char* id, int x, int y0, int y1, bool ball)
    {
        add (new Fader (s, id, x, y0, y1, ball ? BinaryData::cap_ball_png : BinaryData::cap_fader_png,
                        ball ? BinaryData::cap_ball_pngSize : BinaryData::cap_fader_pngSize, 0.82f), id);
    }
    // A speed knob that follows the musical division while Sync is on.
    void synced (const char* syncId, const char* divId, const char* freeId, int x)
    {
        auto* division = knob (divId, x);
        auto* free = knob (freeId, x);
        add (new Lamp (s, syncId, 421, 124, false, { 398, 100, 50, 80 }), syncId);
        attachment = std::make_unique<juce::ParameterAttachment> (*s.getParameter (syncId), [division, free] (float v)
        {
            division->setVisible (v > 0.5f);
            free->setVisible (v <= 0.5f);
        });
        attachment->sendInitialUpdate();
    }

    juce::AudioProcessorValueTreeState& s;
    juce::Component* popupParent;
    juce::Image art;
    juce::Rectangle<int> plate;
    juce::Point<int> origin;
    bool dragging = false;
    juce::OwnedArray<juce::Component> controls;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};
}
