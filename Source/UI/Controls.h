#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// All coordinates are pixels of the 1536 x 1024 artwork (Assets/background.png).
namespace ui
{
const juce::Colour amber { 0xffffb845 }, cream { 0xffe6d5b0 }, panel { 0xff1d1915 };

inline juce::Font font (float h, bool mono = false)
{
    static auto oswald = juce::Typeface::createSystemTypefaceFor (BinaryData::Oswald_ttf, BinaryData::Oswald_ttfSize);
    static auto share = juce::Typeface::createSystemTypefaceFor (BinaryData::ShareTechMono_ttf, BinaryData::ShareTechMono_ttfSize);
    return juce::Font (juce::FontOptions (mono ? share : oswald).withHeight (h));
}

inline void lamp (juce::Graphics& g, juce::Point<float> c, float r)
{
    g.setGradientFill (juce::ColourGradient (amber.withAlpha (0.8f), c.x, c.y, amber.withAlpha (0.0f), c.x + r * 2.0f, c.y, true));
    g.fillEllipse (c.x - r * 2, c.y - r * 2, r * 4, r * 4);
    g.setColour (juce::Colour (0xffffe6a0));
    g.fillEllipse (c.x - r * 0.6f, c.y - r * 0.6f, r * 1.2f, r * 1.2f);
}

// The knob body is part of the artwork; only the pointer is drawn.
struct LookAndFeel : juce::LookAndFeel_V4
{
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, cream);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff6b4520));
        setColour (juce::Slider::thumbColourId, amber);
        setColour (juce::Slider::trackColourId, juce::Colour (0xff6b4520));
        setColour (juce::Slider::textBoxTextColourId, cream);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, cream);
        setColour (juce::ToggleButton::textColourId, cream);
        setColour (juce::AlertWindow::backgroundColourId, panel);
        setColour (juce::AlertWindow::textColourId, cream);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) override
    {
        const bool big = s.getComponentID() == "big";
        const auto sprite = s.getComponentID().startsWith ("cap") || s.getComponentID() == "capbig";
        const auto c = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
        if (sprite)
        {
            const auto img = s.getComponentID() == "capbig" ? juce::ImageCache::getFromMemory (BinaryData::cap_big_png, BinaryData::cap_big_pngSize)
                                                            : juce::ImageCache::getFromMemory (BinaryData::cap_knob_png, BinaryData::cap_knob_pngSize);
            g.drawImage (img, juce::Rectangle<int> (x, y, w, h).toFloat().expanded (big ? 9.0f : 3.0f));
        }
        const float r = (float) juce::jmin (w, h) * 0.5f, angle = start + pos * (end - start);
        juce::Path p;
        p.addRoundedRectangle (-r * 0.055f, -r * (big ? 1.0f : 0.86f), r * 0.11f, r * (big ? 0.8f : 0.58f), r * 0.05f);
        const auto t = juce::AffineTransform::rotation (angle).translated (c.x, c.y);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillPath (p, t.translated (1.5f, 2.0f));
        g.setColour (big ? juce::Colour (0xffd9c39a) : juce::Colour (0xff17120d));
        g.fillPath (p, t);
    }
    juce::Font getPopupMenuFont() override { return font (19.0f); }
};

struct Knob : juce::Slider
{
    Knob (juce::AudioProcessorValueTreeState& s, const char* id, int cx, int cy, int r, juce::Component* popupParent)
        : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)
    {
        const float a = juce::degreesToRadians (135.0f);
        setRotaryParameters (juce::MathConstants<float>::twoPi - a, juce::MathConstants<float>::twoPi + a, true);
        setBounds (cx - r, cy - r, r * 2, r * 2);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, *this);
        auto* p = s.getParameter (id);
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        setPopupDisplayEnabled (true, false, popupParent);
    }
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Base for the custom controls bound to one parameter (values handled as 0..1).
struct Bound : juce::Component
{
    Bound (juce::AudioProcessorValueTreeState& s, const char* id)
        : param (*s.getParameter (id)), attachment (param, [this] (float v) { value = param.convertTo0to1 (v); repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void set (float norm) { attachment.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, norm))); }
    juce::RangedAudioParameter& param;
    float value = 0.0f;
    juce::ParameterAttachment attachment;
};

struct Selector : Bound // the "<  name  >" windows
{
    Selector (juce::AudioProcessorValueTreeState& s, const char* id, int cx, int cy, int width = 224) : Bound (s, id) { setBounds (cx - width / 2, cy - 15, width, 30); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (amber);
        g.setFont (font (getWidth() < 200 ? 20.0f : 23.0f));
        g.drawText (param.getCurrentValueAsText(), getLocalBounds().reduced (34, 0), juce::Justification::centred);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto items = param.getAllValueStrings();
        const int n = items.size(), i = juce::roundToInt (value * (float) (n - 1));
        if (e.x < 36 || e.x > getWidth() - 36)
        {
            set ((float) ((i + (e.x < 36 ? n - 1 : 1)) % n) / (float) (n - 1));
            return;
        }
        juce::PopupMenu m;
        for (int k = 0; k < n; ++k) m.addItem (k + 1, items[k], true, k == i);
        juce::Component::SafePointer<Selector> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, n] (int r)
                         { if (safe != nullptr && r > 0) safe->set ((float) (r - 1) / (float) (n - 1)); });
    }
};

struct Fader : Bound // value 0 sits at y0, value 1 at y1
{
    Fader (juce::AudioProcessorValueTreeState& s, const char* id, int cx, int y0In, int y1In, const void* data, int size, float scale = 1.0f)
        : Bound (s, id), y0 (y0In), y1 (y1In), cap (juce::ImageCache::getFromMemory (data, size))
    {
        if (scale < 1.0f)
            cap = cap.rescaled (juce::roundToInt ((float) cap.getWidth() * scale), juce::roundToInt ((float) cap.getHeight() * scale), juce::Graphics::highResamplingQuality);
        setBounds (cx - 24, juce::jmin (y0, y1) - 22, 48, std::abs (y1 - y0) + 44);
    }
    void paint (juce::Graphics& g) override
    {
        const float y = (float) y0 + value * (float) (y1 - y0) - (float) getY();
        g.drawImageAt (cap, getWidth() / 2 - cap.getWidth() / 2, juce::roundToInt (y) - cap.getHeight() / 2);
    }
    void mouseDown (const juce::MouseEvent& e) override { attachment.beginGesture(); mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        float v = juce::jlimit (0.0f, 1.0f, (float) (e.y + getY() - y0) / (float) (y1 - y0));
        const int steps = param.getNumSteps();
        if (steps < 10) v = std::round (v * (float) (steps - 1)) / (float) (steps - 1);
        attachment.setValueAsPartOfGesture (param.convertFrom0to1 (v));
    }
    void mouseUp (const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        const float turn = wheel.deltaY * (wheel.isReversed ? -1.0f : 1.0f);
        const float direction = y1 < y0 ? 1.0f : -1.0f; // wheel up always moves the handle up
        const int steps = param.getNumSteps();
        if (steps < 10) // switches: one position per notch (touchpads add up small moves)
        {
            travelled += turn * direction;
            if (std::abs (travelled) < 0.08f) return;
            set (value + (travelled > 0 ? 1.0f : -1.0f) / (float) (steps - 1));
            travelled = 0.0f;
        }
        else set (value + turn * direction * 0.35f);
    }
    float travelled = 0.0f;
    int y0, y1;
    juce::Image cap;
};

struct Lamp : Bound // on/off button over a lamp painted in the artwork
{
    Lamp (juce::AudioProcessorValueTreeState& s, const char* id, int cx, int cy, bool paintedLit, juce::Rectangle<int> click = {})
        : Bound (s, id), lit (paintedLit), centre (cx, cy)
    {
        setBounds (click.isEmpty() ? juce::Rectangle<int> (cx - 22, cy - 22, 44, 44) : click);
    }
    void paint (juce::Graphics& g) override
    {
        const auto c = (centre - getPosition()).toFloat();
        const bool isOn = value > 0.5f;
        if (lit && ! isOn) { g.setColour (juce::Colour (0xe0231208)); g.fillEllipse (c.x - 12, c.y - 12, 24, 24); }
        if (! lit && isOn) lamp (g, c, 8.0f);
    }
    void mouseUp (const juce::MouseEvent&) override { set (value > 0.5f ? 0.0f : 1.0f); }
    bool lit;
    juce::Point<int> centre;
};

struct Hotspot : juce::Button // invisible button over painted hardware
{
    Hotspot (juce::Rectangle<int> r, std::function<void()> fn, const juce::String& tip) : juce::Button (tip)
    {
        setBounds (r); onClick = std::move (fn); setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        if (over || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.16f : 0.07f));
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        }
    }
};

// Two-thumb bar for a low cut / high cut pair.
struct Range : juce::Component
{
    Range (juce::AudioProcessorValueTreeState& s, const char* loId, const char* hiId, juce::Rectangle<int> r)
        : lo (*s.getParameter (loId)), hi (*s.getParameter (hiId)),
          loAttach (lo, [this] (float) { repaint(); }), hiAttach (hi, [this] (float) { repaint(); })
    {
        setBounds (r); setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    float px (juce::RangedAudioParameter& p) const { return 12.0f + p.getValue() * (float) (getWidth() - 24); }
    void paint (juce::Graphics& g) override
    {
        const float y = 16.0f;
        g.setColour (juce::Colour (0xff0e0a06)); g.fillRoundedRectangle (6.0f, y - 7, (float) getWidth() - 12, 14, 7);
        g.setColour (amber.withAlpha (0.75f)); g.fillRoundedRectangle (px (lo), y - 4, juce::jmax (0.0f, px (hi) - px (lo)), 8, 4);
        g.setColour (cream);
        for (auto* p : { &lo, &hi }) g.fillRoundedRectangle (px (*p) - 5, y - 13, 10, 26, 3);
        g.setFont (font (15.0f));
        g.drawText (lo.getCurrentValueAsText(), 0, 32, 90, 18, juce::Justification::left);
        g.drawText (hi.getCurrentValueAsText(), getWidth() - 90, 32, 90, 18, juce::Justification::right);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        draggingHi = std::abs ((float) e.x - px (hi)) < std::abs ((float) e.x - px (lo));
        (draggingHi ? hiAttach : loAttach).beginGesture();
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        float v = juce::jlimit (0.0f, 1.0f, (float) (e.x - 12) / (float) (getWidth() - 24));
        v = draggingHi ? juce::jmax (v, lo.getValue()) : juce::jmin (v, hi.getValue());
        auto& p = draggingHi ? hi : lo;
        (draggingHi ? hiAttach : loAttach).setValueAsPartOfGesture (p.convertFrom0to1 (v));
    }
    void mouseUp (const juce::MouseEvent&) override { (draggingHi ? hiAttach : loAttach).endGesture(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const bool high = std::abs ((float) e.x - px (hi)) < std::abs ((float) e.x - px (lo)); // nearest thumb
        auto& p = high ? hi : lo;
        float v = p.getValue() + wheel.deltaY * (wheel.isReversed ? -1.0f : 1.0f) * 0.2f;
        v = juce::jlimit (0.0f, 1.0f, high ? juce::jmax (v, lo.getValue()) : juce::jmin (v, hi.getValue()));
        (high ? hiAttach : loAttach).setValueAsCompleteGesture (p.convertFrom0to1 (v));
    }
    juce::RangedAudioParameter &lo, &hi;
    juce::ParameterAttachment loAttach, hiAttach;
    bool draggingHi = false;
};

// Cream metal button with a lamp; choices cycle on click.
struct Plate : Bound
{
    Plate (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& textIn, juce::Rectangle<int> r)
        : Bound (s, id), text (textIn) { setBounds (r); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcbb995), 0, b.getY(), juce::Colour (0xff85735a), 0, b.getBottom(), false));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (juce::Colour (0xff1c130a)); g.drawRoundedRectangle (b, 6.0f, 2.0f);
        const bool isChoice = param.getNumSteps() == 2 && dynamic_cast<juce::AudioParameterChoice*> (&param) != nullptr;
        auto area = getLocalBounds().reduced (6, 0);
        if (! isChoice)
        {
            const juce::Point<float> c ((float) area.removeFromLeft (20).getCentreX() + 2, b.getCentreY());
            g.setColour (juce::Colour (0xff2a1608)); g.fillEllipse (c.x - 7, c.y - 7, 14, 14);
            if (value > 0.5f) lamp (g, c, 7.0f);
        }
        g.setColour (juce::Colour (0xff1c130a)); g.setFont (font (18.0f));
        g.drawText (isChoice ? param.getCurrentValueAsText() : text, area, juce::Justification::centred);
    }
    void mouseUp (const juce::MouseEvent&) override { set (value > 0.5f ? 0.0f : 1.0f); }
    juce::String text;
};

// Help bubble drawn above the hovered control.
struct Help : juce::Component
{
    Help() { setInterceptsMouseClicks (false, false); setVisible (false); }
    void show (const juce::String& t, juce::Rectangle<int> target, juce::Rectangle<int> limits)
    {
        if (t.isEmpty()) { setVisible (false); return; }
        juce::AttributedString a; a.append (t, font (25.0f), cream); a.setJustification (juce::Justification::centred);
        juce::TextLayout layout; layout.createLayout (a, 390.0f);
        const int w = (int) layout.getWidth() + 24, h = (int) layout.getHeight() + 14;
        int y = target.getY() - h - 6;
        if (y < limits.getY()) y = target.getBottom() + 6; // no room above
        setBounds (juce::Rectangle<int> (target.getCentreX() - w / 2, y, w, h).constrainedWithin (limits));
        text = a; setVisible (true); toFront (false); repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (panel.withAlpha (0.97f)); g.fillRoundedRectangle (b, 7.0f);
        g.setColour (amber); g.drawRoundedRectangle (b, 7.0f, 1.5f);
        text.draw (g, getLocalBounds().toFloat().reduced (10.0f, 6.0f));
    }
    juce::AttributedString text;
};

// Pop-up with the controls that do not fit on the front panel.
struct Extras : juce::Component
{
    Extras (juce::AudioProcessorValueTreeState& s, const juce::String& titleIn, const juce::StringArray& ids, const juce::String& footerIn = {})
        : title (titleIn), footer (footerIn)
    {
        for (auto& id : ids)
        {
            auto* p = s.getParameter (id);
            auto* label = labels.add (new juce::Label ({}, p->getName (64)));
            addAndMakeVisible (label);
            if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
            {
                auto* b = new juce::ToggleButton();
                controls.add (b); addAndMakeVisible (b);
                buttons.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (s, id, *b));
            }
            else
            {
                auto* sl = new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
                controls.add (sl); addAndMakeVisible (sl);
                sliders.add (new juce::AudioProcessorValueTreeState::SliderAttachment (s, id, *sl));
            }
        }
        setSize (380, 44 + ids.size() * 34 + (footer.isEmpty() ? 8 : 34));
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (amber); g.setFont (font (22.0f));
        g.drawText (title, 8, 4, getWidth() - 16, 30, juce::Justification::centred);
        g.setColour (cream); g.setFont (font (15.0f));
        g.drawText (footer, 8, getHeight() - 30, getWidth() - 16, 24, juce::Justification::centred);
    }
    void resized() override
    {
        for (int i = 0; i < controls.size(); ++i)
        {
            labels[i]->setBounds (4, 40 + i * 34, 130, 28);
            controls[i]->setBounds (136, 40 + i * 34, getWidth() - 140, 28);
        }
    }
    juce::String title, footer;
    juce::OwnedArray<juce::Label> labels;
    juce::OwnedArray<juce::Component> controls;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliders;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttons;
};
}
