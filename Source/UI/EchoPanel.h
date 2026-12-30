#pragma once
#include "Controls.h"
#include "../PluginProcessor.h"

namespace ui
{
// Full-screen overlay opened from the screw next to TONE. Panel is 1456 x 904.
class EchoPanel : public juce::Component
{
public:
    EchoPanel (LoboProcessor& p, juce::Component* popupParent) : processor (p), s (p.apvts)
    {
        art = juce::ImageCache::getFromMemory (BinaryData::echo_panel_png, BinaryData::echo_panel_pngSize);
        setBounds (0, 0, 1536, 1180);

        add (new Plate (s, params::echoOn, "POWER", { 270, 34, 130, 44 }), "Enciende o apaga el eco.");
        add (new Plate (s, params::echoSync, "SYNC", { 412, 34, 120, 44 }), "Sincroniza el tiempo con el tempo del DAW.");
        add (new Plate (s, params::echoFreeze, "FREEZE", { 544, 34, 130, 44 }), "Congela las repeticiones en un bucle infinito.");
        add (new Plate (s, params::echoReverse, "REVERSE", { 686, 34, 140, 44 }), "Reproduce los ecos al revés.");
        const char* types[] = { "DIGITAL", "ANALOG", "TAPE", "SLAP", "SATUR", "LO-FI", "DUB", "OIL CAN", "BUCKET", "SPACE", "RADIO", "CASSETTE" };
        const char* about[] = { "Eco limpio y fiel.", "Cálido y oscuro, como un pedal analógico.", "Cinta: saturación y leve desafinación.",
            "Rebote corto de rockabilly (60 a 180 ms).", "Repeticiones muy saturadas.", "Baja resolución y banda estrecha.", "Oscuro y con mucha cola.",
            "Lata de aceite: oscuro y tembloroso.", "Pedal de chips antiguos.", "Tres cabezales de cinta.", "Voz de radio antigua.", "Casete gastado." };
        for (int i = 0; i < 12; ++i) add (new Tab (s, params::echoType, types[i], i, { 842 + (i % 6) * 85, 22 + (i / 6) * 34, 82, 31 }), about[i]);
        add (new Hotspot ({ 1370, 30, 54, 50 }, [this] { setVisible (false); }, "close"), "Cierra el panel Echo.");

        knob (params::echoMix, "ECHO", 140, 250, 64, "Cantidad de eco que se suma a tu sonido.", popupParent);
        knob (params::echoTime, "TIME", 320, 250, 42, "Tiempo entre repeticiones: figura musical con Sync, milisegundos sin Sync.", popupParent);
        knob (params::echoFeedback, "FEEDBACK", 460, 250, 42, "Cuántas veces se repite el eco. Más de 100 % crece hasta saturar.", popupParent);
        auto* kill = new juce::TextButton ("X  KILL");
        kill->onClick = [this] { processor.echo.kill(); };
        kill->setBounds (418, 345, 84, 34);
        kill->setColour (juce::TextButton::buttonColourId, juce::Colour (0xffc3b08a));
        kill->setColour (juce::TextButton::textColourOffId, juce::Colour (0xff1c130a));
        add (kill, "Borra todas las repeticiones al instante.");
        add (new Fader (s, params::echoOffset, 560, 345, 165, BinaryData::cap_ball_png, BinaryData::cap_ball_pngSize),
             "Desfase L/R: arriba acorta el canal R, abajo acorta el canal L.");
        add (new Plate (s, params::echoDotL, "d  L", { 1304, 180, 96, 44 }), "Figura con puntillo en el canal izquierdo.");
        add (new Plate (s, params::echoDotR, "d  R", { 1304, 278, 96, 44 }), "Figura con puntillo en el canal derecho.");

        const char* ids[] = { params::echoScrub, params::echoWidth, params::echoPing, params::echoDuck,
                              params::echoSmooth, params::echoFlux, params::echoGrains, params::echoPitch };
        const char* names[] = { "SCRUB", "WIDTH", "PING", "DUCK", "SMOOTH", "FLUX", "GRAINS", "PITCH" };
        const char* helps[] = { "Mueve el cabezal de lectura, como rascar la cinta. Centro = normal.",
            "Anchura estéreo de los ecos.", "Ping-pong: las repeticiones saltan de un lado al otro.",
            "Baja el eco mientras suena la señal original.", "Suaviza los cambios de tiempo, como una cinta al acelerar.",
            "Variación inestable del tiempo, estilo cinta gastada.", "Divide el eco en granos dispersos.",
            "Afina cada repetición en semitonos." };
        for (int i = 0; i < 8; ++i) knob (ids[i], names[i], 130 + i * 171, 504, 40, helps[i], popupParent);
        add (new Range (s, params::echoLoCut, params::echoHiCut, { 428, 606, 600, 54 }), "Cut: filtra graves y agudos en cada repetición.");

        knob (params::echoInput, "INPUT", 106, 766, 38, "Nivel que entra al eco.", popupParent);
        knob (params::echoVarispeed, "VARISPEED", 248, 766, 38, "Velocidad de la cinta: cambia tiempo y tono a la vez.", popupParent);
        add (new Plate (s, params::echoEqOn, "EQ", { 330, 744, 90, 46 }), "Activa el ecualizador de salida del eco.");
        add (new Plate (s, params::echoLoShape, "", { 438, 714, 100, 40 }), "Forma del corte de graves: suave o resonante.");
        add (new Range (s, params::echoEqLo, params::echoEqHi, { 552, 752, 380, 54 }), "Rango de frecuencias que deja pasar el EQ.");
        add (new Plate (s, params::echoHiShape, "", { 946, 714, 100, 40 }), "Forma del corte de agudos: suave o pronunciado.");
        knob (params::echoComp, "COMPRESS", 1104, 766, 38, "Comprime los ecos para que se mantengan parejos.", popupParent);
        add (new Plate (s, params::echoClip, "CLIP", { 1162, 744, 96, 46 }), "Saturación suave que evita picos.");
        knob (params::echoOutput, "OUTPUT", 1322, 766, 38, "Volumen final de los ecos.", popupParent);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.72f));
        g.drawImageAt (art, ox, oy);
        g.addTransform (juce::AffineTransform::translation ((float) ox, (float) oy));

        plate (g, { 40, 32, 190, 48 }, "ECHO", 34.0f);
        g.setColour (cream); g.setFont (font (34.0f));
        g.drawText ("X", 1370, 30, 54, 50, juce::Justification::centred);

        for (auto& l : labels)
        {
            for (int i = 0; i <= 10; ++i)
            {
                const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
                const auto c = juce::Point<float> ((float) l.x, (float) l.y);
                g.setColour (cream.withAlpha (0.55f));
                g.drawLine ({ c.getPointOnCircumference ((float) l.r + 6, a), c.getPointOnCircumference ((float) l.r + 13, a) }, 2.0f);
            }
            g.setColour (cream); g.setFont (font (20.0f));
            g.drawText (l.text, l.x - 80, l.y + l.r + 14, 160, 24, juce::Justification::centred);
            g.setColour (amber); g.setFont (font (16.0f));
            g.drawText (s.getParameter (l.id)->getCurrentValueAsText(), l.x - 80, l.y + l.r + 38, 160, 20, juce::Justification::centred);
        }
        g.setColour (cream); g.setFont (font (18.0f));
        g.drawText ("L", 540, 124, 40, 20, juce::Justification::centred);
        g.drawText ("R", 540, 368, 40, 20, juce::Justification::centred);
        g.drawText ("CUT", 428, 638, 600, 22, juce::Justification::centred);
        g.drawText ("CUT EQ", 552, 786, 380, 22, juce::Justification::centred);

        // tracks behind the fader
        g.setColour (juce::Colour (0xff0e0a06)); g.fillRoundedRectangle (555, 160, 10, 192, 5);

        // display
        const juce::Rectangle<float> screen (610, 162, 670, 180);
        g.setColour (juce::Colour (0xff100a05)); g.fillRoundedRectangle (screen, 8);
        g.setColour (amber.withAlpha (0.12f));
        for (float x = screen.getX() + 67; x < screen.getRight(); x += 67) g.fillRect (x, screen.getY() + 4, 1.0f, screen.getHeight() - 8);
        const int n = fx::Echo::scopeSize, start = processor.echo.scopePos.load();
        const bool silent = s.getRawParameterValue (params::bypass)->load() > 0.5f;
        g.setColour (amber);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float v = silent ? 0.0f : std::sqrt (juce::jmin (1.0f, processor.echo.scope[(size_t) c][(size_t) ((start + i) % n)].load()));
                const float h = juce::jmax (1.0f, v * 80.0f), mid = screen.getY() + (c == 0 ? 48.0f : 132.0f);
                g.fillRect (screen.getX() + 8 + (float) i * 4.1f, mid - h * 0.5f, 2.4f, h * 0.9f);
            }
        g.setColour (amber); g.setFont (font (22.0f, true));
        g.drawText ("L  " + timeText (0), 610, 126, 670, 30, juce::Justification::centred);
        g.drawText ("R  " + timeText (1), 610, 350, 670, 30, juce::Justification::centred);

        // input / output meters and gain reduction
        auto meter = [&g, silent] (int x, float level)
        {
            g.setColour (juce::Colour (0xff0e0a06)); g.fillRect (x, 722, 9, 92);
            const float t = silent ? 0.0f : juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level, -48.0f) + 48.0f) / 48.0f);
            g.setColour (amber); g.fillRect ((float) x, 814.0f - 92.0f * t, 9.0f, 92.0f * t);
        };
        meter (164, processor.echo.inPeak.load());
        meter (1380, processor.echo.outPeak.load());
        g.setColour (amber); g.setFont (font (18.0f, true));
        g.drawText ("GR " + juce::String (shownGr, 1) + " dB", 1044, 689, 120, 20, juce::Justification::centred);
        g.setColour (juce::Colour (0xff0e0a06)); g.fillRoundedRectangle (1050.0f, 710.0f, 108.0f, 7.0f, 3.0f);
        g.setColour (amber); g.fillRoundedRectangle (1050.0f, 710.0f, 108.0f * juce::jlimit (0.0f, 1.0f, meterGr / 18.0f), 7.0f, 3.0f);
    }

    void refresh() { repaint (ox, oy, 1456, 904); }

    // Called 30 times a second: rises in about 0.2 s, falls in about 1 s; the number changes 4 times a second.
    void tickMeter()
    {
        const bool silent = s.getRawParameterValue (params::bypass)->load() > 0.5f;
        const float now = processor.echo.reduction.exchange (0.0f);
        const float target = silent ? 0.0f : std::abs (now);
        meterGr += (target > meterGr ? 0.15f : 0.035f) * (target - meterGr);
        if (++frames >= 8) { frames = 0; shownGr = meterGr < 0.05f ? 0.0f : meterGr; }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! juce::Rectangle<int> (ox, oy, 1456, 904).contains (e.getPosition())) setVisible (false);
    }

    static constexpr int ox = 40, oy = 138;

private:
    struct Label { const char* id; juce::String text; int x, y, r; };

    struct Tab : Bound // one delay type
    {
        Tab (juce::AudioProcessorValueTreeState& state, const char* id, const char* textIn, int indexIn, juce::Rectangle<int> r)
            : Bound (state, id), text (textIn), index (indexIn) { setBounds (r); }
        void paint (juce::Graphics& g) override
        {
            const bool selected = juce::roundToInt (value * 11.0f) == index;
            g.setColour (selected ? amber : juce::Colour (0xff15100b));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f);
            g.setColour (selected ? juce::Colour (0xff1c130a) : cream);
            g.setFont (font (17.0f));
            g.drawText (text, getLocalBounds(), juce::Justification::centred);
        }
        void mouseUp (const juce::MouseEvent&) override { set ((float) index / 11.0f); }
        juce::String text;
        int index;
    };

    static void plate (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, float h)
    {
        g.setColour (juce::Colour (0xffc3b08a)); g.fillRoundedRectangle (r, 6);
        g.setColour (juce::Colour (0xff1c130a)); g.drawRoundedRectangle (r, 6, 2);
        g.setFont (font (h)); g.drawText (t, r, juce::Justification::centred);
    }
    juce::String timeText (int c) const
    {
        const float t = s.getRawParameterValue (params::echoTime)->load(), o = s.getRawParameterValue (params::echoOffset)->load();
        if (juce::roundToInt (s.getRawParameterValue (params::echoType)->load()) == 3)
            return juce::String (juce::roundToInt (fx::Echo::slapSeconds (t, o, c) * 1000.0f)) + " ms";
        if (s.getRawParameterValue (params::echoSync)->load() > 0.5f)
        {
            const char* names[] = { "1/32", "1/16", "1/8", "1/4", "1/2", "1/1" };
            const bool dotted = s.getRawParameterValue (c == 0 ? params::echoDotL : params::echoDotR)->load() > 0.5f;
            return juce::String (names[fx::Echo::division (t, o, c)]) + (dotted ? "D" : "");
        }
        return juce::String (juce::roundToInt (fx::Echo::freeSeconds (t, o, c) * 1000.0f)) + " ms";
    }
    void add (juce::Component* c, const char* help)
    {
        c->getProperties().set ("help", juce::String::fromUTF8 (help));
        c->setTopLeftPosition (c->getX() + ox, c->getY() + oy);
        if (auto* f = dynamic_cast<Fader*> (c)) { f->y0 += oy; f->y1 += oy; }
        controls.add (c); addAndMakeVisible (c);
    }
    void knob (const char* id, const juce::String& name, int x, int y, int r, const char* help, juce::Component* popupParent)
    {
        auto* k = new Knob (s, id, x, y, r, popupParent);
        k->setComponentID (r > 50 ? "capbig" : "cap");
        k->onValueChange = [this] { refresh(); };
        labels.push_back ({ id, name, x, y, r });
        add (k, help);
    }

    LoboProcessor& processor;
    juce::AudioProcessorValueTreeState& s;
    juce::Image art;
    std::vector<Label> labels;
    float meterGr = 0.0f, shownGr = 0.0f;
    int frames = 0;
    juce::OwnedArray<juce::Component> controls;
};
}
