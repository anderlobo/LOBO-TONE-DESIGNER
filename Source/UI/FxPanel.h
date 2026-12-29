#pragma once
#include "Controls.h"
#include "../PluginProcessor.h"

namespace ui
{
inline juce::String utf (const char* t) { return juce::String::fromUTF8 (t); }

struct ModuleSpec
{
    int module; const char* name; const char* power;
    std::vector<const char*> choices, toggles, knobs;
};

inline const std::vector<ModuleSpec>& moduleSpecs()
{
    using namespace params;
    static const std::vector<ModuleSpec> specs {
        { Chain::noise, "NOISE", noiseOn, { noiseType }, { noiseGate }, { noiseAmount, noiseTone, noiseMix, noiseDucking, noiseWidth, noiseLo, noiseHi } },
        { Chain::wobble, "WOBBLE", wobbleOn, { wobbleType }, { wobbleSync, wobbleStereo }, { wobbleAmount, wobbleDepth, wobbleRate, wobbleDrift, wobbleFlutterRate } },
        { Chain::distort, "DISTORT", distortOn, { distortType }, {}, { distortDrive, distortTone, distortMix, distortBias, distortDyn, distortLo, distortHi } },
        { Chain::digital, "DIGITAL", digitalOn, { digitalType, digitalBits }, {}, { digitalCrush, digitalRate, digitalMix, digitalSmooth, digitalJitter, digitalPre } },
        { Chain::space, "SPACE", spaceOn, { spaceType }, {}, { spaceSize, spaceDecay, spaceMix, spacePre, spaceTone, spaceDamp, spaceMod, spaceVintage, spaceWidth, spaceDuck, spaceLo, spaceHi } },
        { Chain::magnetic, "MAGNETIC", magneticOn, { magneticType }, { magneticStereo }, { magneticSaturation, magneticWarmth, magneticMix, magneticDropouts, magneticHiss, magneticBump, magneticCrosstalk, magneticAge } },
        { Chain::reverse, "REVERSE", revOn, { revMode, revDiv }, { revSync }, { revTime, revMix, revFeedback, revFade, revTone, revChance, revWidth } },
        { Chain::chorus, "CHORUS", choOn, { choMode, choDiv }, { choSync }, { choRate, choDepth, choDelay, choFeedback, choWidth, choTone, choMix } },
        { Chain::tremolo, "TREMOLO", treOn, { treMode, treDiv, treShape, trePattern }, { treSync }, { treRate, treDepth, treSmooth, trePhase, treMix } },
        { Chain::echo, "ECHO", echoOn, {}, {}, {} } };
    return specs;
}

inline juce::String helpFor (const juce::String& id)
{
    static const std::map<juce::String, const char*> text {
        { "noiseType", "Tipo de ruido." }, { "noiseGate", "El ruido solo suena mientras tocas." }, { "noiseAmount", "Cantidad de ruido." },
        { "noiseTone", "Ruido más oscuro o más brillante." }, { "noiseMix", "Mezcla del ruido." }, { "noiseDucking", "Baja el ruido cuando suena la señal." },
        { "noiseWidth", "Anchura estéreo del ruido." }, { "noiseLo", "Quita graves del ruido." }, { "noiseHi", "Quita agudos del ruido." },
        { "wobbleType", "Tipo de movimiento de cinta." }, { "wobbleSync", "Ajusta la velocidad al tempo." }, { "wobbleStereo", "Movimiento distinto en cada canal." },
        { "wobbleAmount", "Intensidad de la desafinación." }, { "wobbleDepth", "Profundidad del movimiento." }, { "wobbleRate", "Velocidad del wow." },
        { "wobbleDrift", "Cuánto se mueve al azar." }, { "wobbleFlutterRate", "Velocidad del flutter." },
        { "distortType", "Tipo de distorsión." }, { "distortDrive", "Cantidad de distorsión." }, { "distortTone", "Brillo de la distorsión." },
        { "distortMix", "Mezcla con la señal limpia." }, { "distortBias", "Asimetría: añade armónicos pares." }, { "distortDyn", "Las notas fuertes distorsionan más." },
        { "distortLo", "La distorsión empieza en esta frecuencia." }, { "distortHi", "La distorsión termina en esta frecuencia." },
        { "digitalType", "Tipo de efecto digital." }, { "digitalBits", "Resolución: 12, 8, 6 o 4 bits." }, { "digitalCrush", "Reduce la resolución." },
        { "digitalRate", "Baja la frecuencia de muestreo." }, { "digitalMix", "Mezcla del efecto." }, { "digitalSmooth", "Suaviza los agudos ásperos." },
        { "digitalJitter", "Reloj inestable, como un sampler viejo." }, { "digitalPre", "Filtro antes de reducir." },
        { "spaceType", "Tipo de sala o reverb." }, { "spaceSize", "Tamaño de la sala." }, { "spaceDecay", "Duración de la cola." }, { "spaceMix", "Cuánta reverb se oye." },
        { "spacePre", "Retardo antes de la reverb." }, { "spaceTone", "Reverb oscura o brillante." }, { "spaceDamp", "Cuánto se apagan los agudos en la cola." },
        { "spaceMod", "Movimiento en la cola." }, { "spaceVintage", "Carácter de equipo antiguo." }, { "spaceWidth", "Anchura estéreo." },
        { "spaceDuck", "La reverb baja mientras tocas." }, { "spaceLo", "Quita graves antes de la reverb." }, { "spaceHi", "Quita agudos antes de la reverb." },
        { "magneticType", "Tipo de cinta." }, { "magneticStereo", "Fallos distintos en cada canal." }, { "magneticSaturation", "Saturación de cinta." },
        { "magneticWarmth", "Calidez: recorta agudos." }, { "magneticMix", "Mezcla del efecto." }, { "magneticDropouts", "Caídas de volumen de cinta dañada." },
        { "magneticHiss", "Soplido de cinta." }, { "magneticBump", "Refuerzo de graves del cabezal." }, { "magneticCrosstalk", "Un canal se cuela en el otro." },
        { "magneticAge", "Envejece la cinta." },
        { "revMode", "Cómo se voltea el audio." }, { "revDiv", "Longitud musical del trozo (con Sync)." }, { "revSync", "Sigue el tempo." },
        { "revTime", "Longitud del trozo sin Sync." }, { "revMix", "Mezcla con la señal original." }, { "revFeedback", "Repite lo ya volteado." },
        { "revFade", "Suaviza el inicio y el final." }, { "revTone", "Brillo del audio volteado." }, { "revChance", "Probabilidad de voltear cada trozo." },
        { "revWidth", "Desplaza el canal derecho." },
        { "choMode", "Tipo de chorus." }, { "choDiv", "Velocidad musical (con Sync)." }, { "choSync", "Sigue el tempo." }, { "choRate", "Velocidad." },
        { "choDepth", "Profundidad de la modulación." }, { "choDelay", "Retardo base: más es más grueso." }, { "choFeedback", "Realimentación, hacia flanger." },
        { "choWidth", "Anchura estéreo." }, { "choTone", "Brillo del chorus." }, { "choMix", "Mezcla." },
        { "treMode", "Suave, vibey, gated, paneo o armónico." }, { "treDiv", "Figura musical (con Sync)." }, { "treShape", "Forma de la onda." },
        { "trePattern", "Patrón del modo Gated." }, { "treSync", "Sigue el tempo." }, { "treRate", "Velocidad sin Sync." }, { "treDepth", "Intensidad." },
        { "treSmooth", "Suaviza los cortes." }, { "trePhase", "Desfase entre izquierda y derecha." }, { "treMix", "Mezcla." } };
    const auto it = text.find (id);
    return it == text.end() ? juce::String() : utf (it->second);
}

// Full-screen page with every option of one module. Panel is 1240 x 600.
class FxPanel : public juce::Component
{
public:
    static constexpr int ox = 148, oy = 200;

    FxPanel (LoboProcessor& p, juce::Component* popupParentIn) : s (p.apvts), popupParent (popupParentIn)
    {
        art = juce::ImageCache::getFromMemory (BinaryData::fx_panel_png, BinaryData::fx_panel_pngSize);
        setBounds (0, 0, 1536, 1100);
    }

    void open (const ModuleSpec& m)
    {
        spec = &m; controls.clear(); labels.clear(); windows.clear();
        add (new Plate (s, m.power, "POWER", { 250, 22, 130, 46 }), utf ("Enciende o apaga el módulo."));
        if (m.module == Chain::space) button ("RETRO VIBES", { 650, 26, 190, 40 }, "Ambientes clásicos listos para usar.", [this] { vibes(); });
        button ("RANDOM", { 860, 26, 130, 40 }, "Valores al azar para buscar ideas.", [this] { randomise(); });
        button ("RESET", { 1004, 26, 110, 40 }, "Vuelve a los valores iniciales.", [this] { reset(); });
        add (new Hotspot ({ 1150, 22, 54, 48 }, [this] { setVisible (false); }, "close"), "Cierra esta pantalla.");

        int x = 40;
        for (auto* id : m.choices)
        {
            windows.push_back ({ x, 108, 224, 32 });
            add (new Selector (s, id, x + 112, 124), helpFor (id));
            x += 236;
        }
        for (auto* id : m.toggles)
        {
            auto name = s.getParameter (id)->getName (40).toUpperCase();
            name = name.fromLastOccurrenceOf (" ", false, false);
            add (new Plate (s, id, name, { x, 102, 130, 44 }), helpFor (id));
            x += 142;
        }
        const int total = (int) m.knobs.size(), perRow = total > 6 ? (total + 1) / 2 : total;
        for (int i = 0; i < total; ++i)
        {
            const int row = i / perRow, inRow = juce::jmin (perRow, total - row * perRow), col = i % perRow;
            const int cx = 620 - (inRow - 1) * 96 + col * 192, cy = total > 6 ? 228 + row * 188 : 320;
            auto* k = new Knob (s, m.knobs[(size_t) i], cx, cy, 44, popupParent);
            k->setComponentID ("cap");
            k->onValueChange = [this] { repaint(); };
            labels.push_back ({ m.knobs[(size_t) i], cx, cy });
            add (k, helpFor (m.knobs[(size_t) i]));
        }
        setVisible (true);
        toFront (false);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (spec == nullptr) return;
        g.fillAll (juce::Colours::black.withAlpha (0.72f));
        g.drawImageAt (art, ox, oy);
        g.addTransform (juce::AffineTransform::translation ((float) ox, (float) oy));
        g.setColour (juce::Colour (0xffc3b08a)); g.fillRoundedRectangle (40, 22, 190, 46, 6);
        g.setColour (juce::Colour (0xff1c130a)); g.drawRoundedRectangle (40, 22, 190, 46, 6, 2);
        g.setFont (font (32.0f)); g.drawText (spec->name, 40, 22, 190, 46, juce::Justification::centred);
        g.setColour (cream); g.setFont (font (34.0f)); g.drawText ("X", 1150, 22, 54, 48, juce::Justification::centred);

        for (auto& w : windows)
        {
            g.setColour (juce::Colour (0xff100a05)); g.fillRoundedRectangle (w.toFloat(), 6);
            g.setColour (amber); g.setFont (font (18.0f));
            g.drawText ("<", w.withWidth (34), juce::Justification::centred);
            g.drawText (">", w.withTrimmedLeft (w.getWidth() - 34), juce::Justification::centred);
        }
        for (auto& l : labels)
        {
            const juce::Point<float> c ((float) l.x, (float) l.y);
            g.setColour (cream.withAlpha (0.55f));
            for (int i = 0; i <= 10; ++i)
            {
                const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
                g.drawLine ({ c.getPointOnCircumference (50.0f, a), c.getPointOnCircumference (57.0f, a) }, 2.0f);
            }
            auto* p = s.getParameter (l.id);
            auto name = p->getName (40);
            for (auto* prefix : { "Noise ", "Wobble ", "Distort ", "Digital ", "Space ", "Reverb ", "Magnetic ", "Reverse ", "Chorus ", "Tremolo " })
                if (name.startsWith (prefix)) name = name.fromFirstOccurrenceOf (" ", false, false);
            g.setColour (cream); g.setFont (font (22.0f)); g.drawText (name.toUpperCase(), l.x - 95, l.y + 58, 190, 26, juce::Justification::centred);
            g.setColour (amber); g.setFont (font (18.0f)); g.drawText (p->getCurrentValueAsText(), l.x - 95, l.y + 84, 190, 22, juce::Justification::centred);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! juce::Rectangle<int> (ox, oy, 1240, 600).contains (e.getPosition())) setVisible (false);
    }

private:
    struct Label { const char* id; int x, y; };

    void add (juce::Component* c, const juce::String& help)
    {
        c->getProperties().set ("help", help);
        c->setTopLeftPosition (c->getX() + ox, c->getY() + oy);
        controls.add (c); addAndMakeVisible (c);
    }
    void button (const char* text, juce::Rectangle<int> r, const char* help, std::function<void()> fn)
    {
        auto* b = new juce::TextButton (text);
        b->setBounds (r);
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xffc3b08a));
        b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xff1c130a));
        b->onClick = std::move (fn);
        add (b, utf (help));
    }
    void set (const char* id, float value)
    {
        auto* p = s.getParameter (id);
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture();
    }
    void randomise()
    {
        auto& random = juce::Random::getSystemRandom();
        for (auto* id : spec->choices) s.getParameter (id)->setValueNotifyingHost (random.nextFloat());
        for (auto* id : spec->knobs)
        {
            const juce::String name (id);
            if (name.endsWith ("Mix") || name.endsWith ("Lo") || name.endsWith ("Hi") || name.endsWith ("Width") || name == "digitalPre") continue;
            s.getParameter (id)->setValueNotifyingHost (0.1f + 0.65f * random.nextFloat());
        }
        repaint();
    }
    void reset()
    {
        for (auto* list : { &spec->choices, &spec->toggles, &spec->knobs })
            for (auto* id : *list)
            {
                auto* p = s.getParameter (id);
                p->setValueNotifyingHost (p->getDefaultValue());
            }
        repaint();
    }
    void vibes()
    {
        struct Vibe { const char* name; int type; float size, decay, mix, pre, tone, vintage; };
        static const Vibe list[] = {
            { "Cuarto 60s", 1, 0.3f, 0.2f, 0.18f, 5, 0.4f, 0.5f },     { "Estudio Chamber 70s", 4, 0.45f, 0.4f, 0.22f, 18, 0.45f, 0.4f },
            { "Placa Dorada", 0, 0.55f, 0.5f, 0.25f, 12, 0.6f, 0.3f }, { "Muelle Surf", 3, 0.5f, 0.55f, 0.35f, 0, 0.55f, 0.45f },
            { "Digital 80s", 8, 0.6f, 0.55f, 0.3f, 40, 0.65f, 0.6f },  { "Gran Auditorio", 5, 0.75f, 0.6f, 0.3f, 35, 0.45f, 0.2f },
            { "Catedral", 6, 0.9f, 0.75f, 0.38f, 60, 0.4f, 0.15f },    { "Atmósfera", 7, 0.95f, 0.85f, 0.55f, 80, 0.5f, 0.25f },
            { "Ambiente Sutil", 1, 0.45f, 0.25f, 0.1f, 10, 0.5f, 0.15f } };
        juce::PopupMenu menu;
        for (int i = 0; i < (int) std::size (list); ++i) menu.addItem (i + 1, utf (list[i].name));
        juce::Component::SafePointer<FxPanel> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            const auto& v = list[r - 1];
            safe->set (params::spaceOn, 1.0f); safe->set (params::spaceType, (float) v.type); safe->set (params::spaceSize, v.size);
            safe->set (params::spaceDecay, v.decay); safe->set (params::spaceMix, v.mix); safe->set (params::spacePre, v.pre);
            safe->set (params::spaceTone, v.tone); safe->set (params::spaceVintage, v.vintage);
            safe->repaint();
        });
    }

    juce::AudioProcessorValueTreeState& s;
    juce::Component* popupParent;
    juce::Image art;
    const ModuleSpec* spec = nullptr;
    std::vector<Label> labels;
    std::vector<juce::Rectangle<int>> windows;
    juce::OwnedArray<juce::Component> controls;
};

// Signal chain at the bottom: drag to reorder, click to open, dot to switch on/off.
class ChainBar : public juce::Component
{
public:
    std::function<void (const ModuleSpec&)> onOpen;

    explicit ChainBar (LoboProcessor& p) : processor (p)
    {
        art = juce::ImageCache::getFromMemory (BinaryData::echo_panel_png, BinaryData::echo_panel_pngSize);
        setBounds (0, 1024, 1536, 76);
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        getProperties().set ("help", utf ("Cadena de señal, de izquierda a derecha. Arrastra para reordenar, clic para abrir, punto para encender."));
    }

    void refresh()
    {
        int now = 0;
        for (auto& m : moduleSpecs()) now = now * 2 + (isOn (m) ? 1 : 0);
        const auto order = processor.chain.get();
        if (now != shownState || order != shownOrder) { shownState = now; shownOrder = order; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        g.drawImage (art, 0, 0, getWidth(), getHeight(), 30, 700, 1390, 160);
        g.setColour (cream); g.setFont (font (20.0f));
        g.drawText (utf ("SEÑAL >"), 8, 0, 96, getHeight(), juce::Justification::centred);
        const auto order = processor.chain.get();
        for (int i = 0; i < Chain::count; ++i)
            if (! (dragging && i == from)) block (g, order[(size_t) i], (float) slotX (i), false);
        if (dragging)
        {
            g.setColour (amber); g.fillRect (slotX (to) + (to > from ? width - 4 : -4), 8, 5, 60);
            block (g, order[(size_t) from], (float) (mouseX - width / 2), true);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        from = to = slotAt (e.x); dragging = false; mouseX = e.x;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (from < 0 || e.getDistanceFromDragStart() < 8) return;
        dragging = true; mouseX = e.x;
        to = juce::jlimit (0, Chain::count - 1, (e.x - start) / width);
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (from < 0) return;
        const auto& spec = moduleSpecs()[(size_t) processor.chain.get()[(size_t) from]];
        if (dragging)
        {
            if (to != from) { processor.chain.move (from, to); processor.presets.setModified(); }
        }
        else if (e.x - slotX (from) < 34)
        {
            auto* p = processor.apvts.getParameter (spec.power);
            p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture();
        }
        else if (onOpen) onOpen (spec);
        dragging = false; from = -1;
        repaint();
    }

private:
    static constexpr int start = 108, width = 141;
    static int slotX (int i) { return start + i * width; }
    int slotAt (int x) const { return x < start || x >= slotX (Chain::count) ? -1 : (x - start) / width; }
    bool isOn (const ModuleSpec& m) const { return processor.apvts.getRawParameterValue (m.power)->load() > 0.5f; }

    void block (juce::Graphics& g, int module, float x, bool lifted)
    {
        const auto& spec = moduleSpecs()[(size_t) module];
        const juce::Rectangle<float> r (x + 3.0f, lifted ? 8.0f : 14.0f, (float) width - 6.0f, 48.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcbb995), 0, r.getY(), juce::Colour (0xff85735a), 0, r.getBottom(), false));
        g.setOpacity (isOn (spec) ? 1.0f : 0.55f);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colour (0xff1c130a)); g.drawRoundedRectangle (r, 6.0f, 2.0f);
        const juce::Point<float> dot (r.getX() + 17.0f, r.getCentreY());
        g.fillEllipse (dot.x - 8, dot.y - 8, 16, 16);
        if (isOn (spec)) lamp (g, dot, 7.0f);
        g.setColour (juce::Colour (0xff1c130a)); g.setFont (font (21.0f));
        g.drawText (spec.name, r.withTrimmedLeft (30.0f), juce::Justification::centred);
    }

    LoboProcessor& processor;
    juce::Image art;
    Chain::Order shownOrder {};
    int shownState = -1, from = -1, to = -1, mouseX = 0;
    bool dragging = false;
};
}
