#include "PluginEditor.h"

static juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.millisecondsBeforeSaving = 0;
    return o;
}

LoboEditor::LoboEditor (LoboProcessor& p) : AudioProcessorEditor (p), processor (p),
    settings (PresetManager::folder().getSiblingFile ("settings.xml"), settingsOptions())
{
    helpOn = settings.getBoolValue ("help", true);
    using namespace ui;
    setLookAndFeel (&look);
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);
    addAndMakeVisible (canvas);
    canvas.setSize (artW, artH);
    canvas.setOpaque (true);
    auto& s = processor.apvts;

    auto add = [this] (juce::Component* c) { controls.add (c); canvas.addAndMakeVisible (c); };
    auto knob = [&] (const char* id, int x, int y, int r) { auto* k = new Knob (s, id, x, y, r, &canvas); add (k); return k; };

    knob (params::noiseAmount, 168, 338, 36);   knob (params::noiseTone, 348, 338, 36);
    knob (params::wobbleAmount, 652, 337, 36);  knob (params::wobbleDepth, 830, 338, 36);
    knob (params::distortDrive, 1132, 338, 36); knob (params::distortTone, 1298, 338, 36);
    knob (params::digitalCrush, 168, 616, 36);  knob (params::digitalRate, 341, 619, 36);
    knob (params::spaceSize, 621, 616, 36);     knob (params::spaceDecay, 769, 616, 36);   knob (params::spaceMix, 915, 616, 36);
    knob (params::magneticSaturation, 1133, 616, 36); knob (params::magneticWarmth, 1300, 616, 36);
    knob (params::toneBass, 537, 846, 28);      knob (params::toneLowMid, 643, 845, 28);   knob (params::toneMid, 752, 847, 28);
    knob (params::toneHighMid, 857, 845, 28);   knob (params::toneTreble, 964, 846, 28);
    knob (params::masterMix, 1310, 70, 34);
    knob (params::magnitude, 1170, 850, 64)->setComponentID ("big");

    add (new Selector (s, params::noiseType, 264, 250));   add (new Selector (s, params::wobbleType, 754, 251));
    add (new Selector (s, params::distortType, 1248, 251)); add (new Selector (s, params::digitalType, 264, 534));
    add (new Selector (s, params::spaceType, 760, 534));   add (new Selector (s, params::magneticType, 1244, 534));

    add (new Fader (s, params::noiseMix, 461, 390, 283, BinaryData::cap_fader_png, BinaryData::cap_fader_pngSize));
    add (new Fader (s, params::distortType, 1409, 276, 387, BinaryData::cap_ball_png, BinaryData::cap_ball_pngSize));
    add (new Fader (s, params::digitalBits, 441, 558, 661, BinaryData::cap_ball_png, BinaryData::cap_ball_pngSize));
    add (new Fader (s, params::magneticType, 1401, 561, 665, BinaryData::cap_ball_png, BinaryData::cap_ball_pngSize));

    add (new Lamp (s, params::noiseOn, 76, 199, true));      add (new Lamp (s, params::wobbleOn, 576, 199, true));
    add (new Lamp (s, params::distortOn, 1064, 199, true));  add (new Lamp (s, params::digitalOn, 76, 487, true));
    add (new Lamp (s, params::spaceOn, 576, 487, true));     add (new Lamp (s, params::magneticOn, 1064, 487, true));
    add (new Lamp (s, params::wobbleSync, 949, 283, true, { 920, 268, 60, 80 }));
    add (new Lamp (s, params::bypass, 1339, 790, true, { 1312, 762, 186, 56 }));
    add (new Lamp (s, params::oversample, 1340, 851, false, { 1312, 823, 186, 56 }));
    add (new Lamp (s, params::hq, 1340, 912, false, { 1312, 884, 186, 56 }));

    auto& presets = processor.presets;
    add (new Hotspot ({ 546, 50, 42, 54 }, [&presets] { presets.step (-1); }, "Previous preset"));
    add (new Hotspot ({ 946, 50, 42, 54 }, [&presets] { presets.step (1); }, "Next preset"));
    add (new Hotspot ({ 592, 52, 350, 50 }, [this] { showPresetMenu(); }, "Presets"));
    add (new Hotspot ({ 1017, 54, 48, 46 }, [this] { askPresetName(); }, "Save preset"));
    add (new Hotspot ({ 1085, 54, 48, 46 }, [this] { processor.presets.toggleFavourite(); canvas.repaint(); }, "Favourite"));

    // Module name plates open the page with every option of that module.
    auto plate = [&] (juce::Rectangle<int> r, int module)
    {
        add (new Hotspot (r, [this, module] { openModule (moduleSpecs()[(size_t) module]); }, moduleSpecs()[(size_t) module].name));
    };
    plate ({ 104, 178, 156, 38 }, Chain::noise);    plate ({ 606, 178, 184, 38 }, Chain::wobble);
    plate ({ 1094, 178, 188, 38 }, Chain::distort); plate ({ 104, 466, 172, 38 }, Chain::digital);
    plate ({ 606, 466, 144, 38 }, Chain::space);    plate ({ 1096, 466, 190, 38 }, Chain::magnetic);
    add (new Hotspot ({ 70, 16, 440, 122 }, [this]
    {
        showExtras ({ 70, 16, 440, 122 }, "INPUT / OUTPUT", { params::inGain, params::outGain, params::width });
    }, "Input, output and about"));

    // gear button (settings) next to the heart
    add (new Hotspot ({ 1142, 54, 48, 46 }, [this] { showSettings(); }, "settings"));
    // the screw next to TONE opens the Echo panel
    echoPanel = std::make_unique<EchoPanel> (processor, &canvas);
    add (new Hotspot ({ 830, 738, 42, 42 }, [this] { openModule (moduleSpecs()[Chain::echo]); }, "echo"));
    chainBar = std::make_unique<ChainBar> (processor);
    chainBar->onOpen = [this] (const ModuleSpec& m) { openModule (m); };
    canvas.addAndMakeVisible (*chainBar);
    fxPanel = std::make_unique<FxPanel> (processor, &canvas);
    canvas.addChildComponent (*fxPanel);
    canvas.addChildComponent (*echoPanel);
    canvas.addChildComponent (help);

    // Help texts, matched by position (same order everywhere on the artwork).
    const std::pair<juce::Point<int>, const char*> texts[] = {
        { { 168, 338 }, "Noise Amount: cantidad de ruido de fondo." }, { { 348, 338 }, "Noise Tone: ruido más oscuro o más brillante." },
        { { 461, 340 }, "Noise Mix: mezcla del ruido." }, { { 652, 337 }, "Wobble Amount: intensidad de la desafinación de cinta." },
        { { 830, 338 }, "Wobble Depth: profundidad del movimiento." }, { { 949, 308 }, "Sync: ajusta la velocidad del wobble al tempo." },
        { { 1132, 338 }, "Drive: cantidad de distorsión." }, { { 1298, 338 }, "Distort Tone: brillo de la distorsión." },
        { { 1409, 331 }, "Tipo de distorsión: Tube, Tape, Pre o Fuzz." }, { { 168, 616 }, "Crush: reduce la resolución en bits." },
        { { 341, 619 }, "Rate: baja la frecuencia de muestreo." }, { { 441, 609 }, "Bits: 12, 8, 6 o 4." },
        { { 621, 616 }, "Size: tamaño de la sala." }, { { 769, 616 }, "Decay: duración de la cola." }, { { 915, 616 }, "Mix: cantidad de reverb." },
        { { 1133, 616 }, "Saturation: saturación de cinta." }, { { 1300, 616 }, "Warmth: recorta agudos para dar calidez." },
        { { 1401, 613 }, "Tipo de cinta: Tape, Cassette, Reel o VHS." }, { { 537, 846 }, "Bass: graves (100 Hz)." },
        { { 643, 845 }, "Low Mid: medios graves (300 Hz)." }, { { 752, 847 }, "Mid: medios (1 kHz)." },
        { { 857, 845 }, "High Mid: medios agudos (3,5 kHz)." }, { { 964, 846 }, "Treble: agudos (9 kHz)." },
        { { 1310, 70 }, "Mix general: sonido original frente a procesado." }, { { 1170, 850 }, "Magnitude: intensidad de todos los módulos." },
        { { 264, 250 }, "Tipo de ruido." }, { { 754, 251 }, "Tipo de wobble." }, { { 1248, 251 }, "Tipo de distorsión." },
        { { 264, 534 }, "Tipo de efecto digital." }, { { 760, 534 }, "Tipo de reverb." }, { { 1244, 534 }, "Tipo de cinta." },
        { { 76, 199 }, "Enciende o apaga Noise." }, { { 576, 199 }, "Enciende o apaga Wobble." }, { { 1064, 199 }, "Enciende o apaga Distort." },
        { { 76, 487 }, "Enciende o apaga Digital." }, { { 576, 487 }, "Enciende o apaga Space." }, { { 1064, 487 }, "Enciende o apaga Magnetic." },
        { { 1405, 790 }, "Bypass: oye la señal sin efecto." }, { { 1405, 851 }, "Oversample: menos aliasing en la distorsión." },
        { { 1405, 912 }, "HQ: oversampling 4x (usa más CPU)." }, { { 567, 77 }, "Preset anterior." }, { { 967, 77 }, "Preset siguiente." },
        { { 767, 77 }, "Lista de presets." }, { { 1041, 77 }, "Guardar preset." }, { { 1109, 77 }, "Marcar como favorito." },
        { { 1166, 77 }, "Configuración." }, { { 851, 759 }, "Echo: abre el panel de eco." },
        { { 182, 197 }, "Más controles de Noise." }, { { 698, 197 }, "Más controles de Wobble." }, { { 1188, 197 }, "Más controles de Distort." },
        { { 190, 485 }, "Más controles de Digital." }, { { 678, 485 }, "Más controles de Space." }, { { 1191, 485 }, "Más controles de Magnetic." },
        { { 290, 77 }, "Input, Output y Width." } };
    for (auto* c : controls)
        for (auto& [point, text] : texts)
            if (c->getBounds().getCentre().getDistanceFrom (point) < 8)
                c->getProperties().set ("help", juce::String::fromUTF8 (text));

    setResizable (true, true);
    setResizeLimits (artW / 2, artH / 2, artW, artH);
    getConstrainer()->setFixedAspectRatio ((double) artW / artH);
    const int w = juce::jlimit (artW / 2, artW, (int) s.state.getProperty ("uiWidth", 1152));
    setSize (w, w * artH / artW);
    ready = true;
    startTimerHz (30);
}

LoboEditor::~LoboEditor()
{
    stopTimer();
    juce::PopupMenu::dismissAllActiveMenus();
    setLookAndFeel (nullptr);
}

void LoboEditor::resized()
{
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) artW));
    if (ready) processor.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}

void LoboEditor::paintCanvas (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageAt (background, 0, 0);

    g.setColour (ui::amber);
    g.setFont (ui::font (28.0f, true));
    g.drawText (shownName, 600, 56, 334, 42, juce::Justification::centred);
    if (! shownFavourite) // dim the painted heart
    {
        g.setColour (juce::Colour (0x99100c08));
        g.fillRoundedRectangle (1095.0f, 64.0f, 29.0f, 26.0f, 8.0f);
    }

    // VU needles: 0 VU = -18 dBFS.
    for (int i = 0; i < 2; ++i)
    {
        static const float scale[][2] = { { -20, -55 }, { -10, -33 }, { -7, -17 }, { -5, -6 }, { -3, 11 }, { 0, 24 }, { 1, 34 }, { 3, 48 } };
        float angle = scale[0][1];
        for (int k = 1; k < 8; ++k)
            if (vu[(size_t) i] > scale[k - 1][0])
                angle = juce::jmap (juce::jmin (vu[(size_t) i], scale[k][0]), scale[k - 1][0], scale[k][0], scale[k - 1][1], scale[k][1]);
        const juce::Point<float> pivot (i == 0 ? 148.0f : 349.0f, 898.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (i == 0 ? 62 : 262, 786, 174, 106);
        g.setColour (juce::Colour (0xff1a0d04));
        g.drawLine ({ pivot, pivot.getPointOnCircumference (96.0f, juce::degreesToRadians (angle)) }, 2.6f);
    }
    if (bypassShown) // meters switched off
    {
        g.setColour (juce::Colour (0xdd0c0703));
        for (float x : { 55.0f, 255.0f }) g.fillRoundedRectangle (x, 778.0f, 185.0f, 120.0f, 14.0f);
    }

    // gear button
    g.setColour (juce::Colour (0xffc3ae86)); g.fillRoundedRectangle (1143.0f, 55.0f, 46.0f, 45.0f, 7.0f);
    g.setColour (juce::Colour (0xff2a1c0e)); g.drawRoundedRectangle (1143.0f, 55.0f, 46.0f, 45.0f, 7.0f, 3.0f);
    const juce::Point<float> gear (1166.0f, 77.5f);
    for (int t = 0; t < 8; ++t)
        g.drawLine ({ gear.getPointOnCircumference (7.0f, (float) t * 0.7854f), gear.getPointOnCircumference (14.0f, (float) t * 0.7854f) }, 5.0f);
    g.drawEllipse (gear.x - 7.0f, gear.y - 7.0f, 14.0f, 14.0f, 4.5f);

    // Echo screw
    const auto screw = juce::ImageCache::getFromMemory (BinaryData::screw_png, BinaryData::screw_pngSize);
    ui::lamp (g, { 851.0f, 759.0f }, 12.0f);
    g.drawImage (screw, { 833.0f, 741.0f, 36.0f, 36.0f });
    g.setColour (juce::Colour (0xffc3b08a));
    g.fillRoundedRectangle (873.0f, 746.0f, 58.0f, 27.0f, 4.0f);
    g.setColour (juce::Colour (0xff1c130a));
    g.drawRoundedRectangle (873.0f, 746.0f, 58.0f, 27.0f, 4.0f, 2.0f);
    g.setFont (ui::font (19.0f));
    g.drawText ("ECHO", 873, 746, 58, 27, juce::Justification::centred);
}

void LoboEditor::timerCallback()
{
    updateHelp();
    chainBar->refresh();
    const bool bypassed = processor.apvts.getRawParameterValue (params::bypass)->load() > 0.5f;
    if (bypassed != bypassShown)
    {
        bypassShown = bypassed;
        if (bypassed) vu = { -20.0f, -20.0f };
        canvas.repaint (50, 772, 400, 130);
    }
    if (echoPanel->isVisible()) { echoPanel->tickMeter(); echoPanel->refresh(); }
    const std::array<float, 2> level { processor.levelL.load(), processor.levelR.load() };
    for (int i = 0; i < 2; ++i)
    {
        const float target = bypassed ? -20.0f : juce::jlimit (-20.0f, 3.0f, juce::Decibels::gainToDecibels (level[(size_t) i], -80.0f) + 18.0f);
        const float next = vu[(size_t) i] + 0.25f * (target - vu[(size_t) i]);
        if (std::abs (next - vu[(size_t) i]) > 0.02f)
        {
            vu[(size_t) i] = next;
            canvas.repaint (i == 0 ? 62 : 262, 786, 174, 106);
        }
    }

    auto& presets = processor.presets;
    const auto name = presets.currentName() + (presets.isModified() ? " *" : "");
    const bool favourite = presets.isFavourite (presets.currentName());
    if (name != shownName || favourite != shownFavourite)
    {
        shownName = name;
        shownFavourite = favourite;
        canvas.repaint (540, 40, 600, 70);
    }
}

void LoboEditor::showPresetMenu()
{
    auto& presets = processor.presets;
    presets.rescan();
    const auto& bank = presets.presets();
    juce::PopupMenu menu, favourites;
    juce::StringArray categories;
    for (auto& p : bank) categories.addIfNotAlreadyThere (p.category);

    for (size_t i = 0; i < bank.size(); ++i)
        if (presets.isFavourite (bank[i].name))
            favourites.addItem ((int) i + 1, bank[i].name, true, bank[i].name == presets.currentName());
    menu.addSubMenu ("Favourites", favourites, favourites.getNumItems() > 0);

    for (auto& category : categories)
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < bank.size(); ++i)
            if (bank[i].category == category)
                sub.addItem ((int) i + 1, bank[i].name, true, bank[i].name == presets.currentName());
        menu.addSubMenu (category, sub);
    }
    menu.addSeparator();
    menu.addItem (1001, "Save as...");
    menu.addItem (1002, "Delete current user preset", presets.currentIsUser());

    juce::Component::SafePointer<LoboEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (canvas.localAreaToGlobal (juce::Rectangle<int> (592, 52, 350, 50))),
        [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1001)      safe->askPresetName();
            else if (r == 1002) safe->processor.presets.deleteCurrent();
            else                safe->processor.presets.load (r - 1);
        });
}

void LoboEditor::askPresetName()
{
    dialog = std::make_unique<juce::AlertWindow> ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
    dialog->setLookAndFeel (&look);
    dialog->addTextEditor ("name", "My Preset");
    dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    addAndMakeVisible (*dialog);
    dialog->centreAroundComponent (this, dialog->getWidth(), dialog->getHeight());
    juce::Component::SafePointer<LoboEditor> safe (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr || safe->dialog == nullptr) return;
        if (result == 1) safe->processor.presets.save (safe->dialog->getTextEditorContents ("name"));
        safe->dialog->setVisible (false);
    }), false);
}

void LoboEditor::showExtras (juce::Rectangle<int> from, const juce::String& title, const juce::StringArray& ids, const juce::String& footer)
{
    auto content = std::make_unique<ui::Extras> (processor.apvts, title, ids, footer);
    content->setLookAndFeel (&look);
    juce::CallOutBox::launchAsynchronously (std::move (content), getLocalArea (&canvas, from), this);
}

void LoboEditor::openModule (const ui::ModuleSpec& m)
{
    if (m.module == Chain::echo) { fxPanel->setVisible (false); echoPanel->setVisible (true); echoPanel->toFront (false); }
    else { echoPanel->setVisible (false); fxPanel->open (m); }
    help.toFront (false);
}

void LoboEditor::updateHelp()
{
    auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    while (under != nullptr && ! under->getProperties().contains ("help")) under = under->getParentComponent();
    if (under != nullptr && ! canvas.isParentOf (under)) under = nullptr;
    if (under != hovered) { hovered = under; hoverStart = juce::Time::getMillisecondCounter(); help.setVisible (false); }

    const bool busy = juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown();
    if (! helpOn || hovered == nullptr || busy) help.setVisible (false);
    else if (! help.isVisible() && juce::Time::getMillisecondCounter() - hoverStart > 450)
        help.show (hovered->getProperties()["help"].toString(), canvas.getLocalArea (hovered, hovered->getLocalBounds()), canvas.getLocalBounds());
}

namespace
{
struct SettingsBox : juce::Component
{
    SettingsBox (bool helpOn, std::function<void (bool)> changed)
    {
        toggle.setButtonText (juce::String::fromUTF8 ("Mostrar ayuda sobre los botones"));
        toggle.setToggleState (helpOn, juce::dontSendNotification);
        toggle.onClick = [this, changed] { changed (toggle.getToggleState()); };
        addAndMakeVisible (toggle);
        toggle.setBounds (20, 52, 320, 32);
        setSize (360, 228);
    }
    void paint (juce::Graphics& g) override
    {
        auto line = [&g] (const char* t, int y, float size, juce::Colour c)
        {
            g.setColour (c); g.setFont (ui::font (size));
            g.drawText (juce::String::fromUTF8 (t), 0, y, 360, (int) size + 8, juce::Justification::centred);
        };
        line ("CONFIGURACI\xc3\x93N", 8, 24.0f, ui::amber);
        line ("CREADOR", 104, 18.0f, ui::amber);
        line ("Creado por Anderson El Lobo \xc3\x81lvarez", 132, 19.0f, ui::cream);
        line ("by Ander El Lobo", 160, 16.0f, ui::cream);
        line ("LOBO Tone Designer " JucePlugin_VersionString, 194, 14.0f, ui::cream.withAlpha (0.6f));
    }
    juce::ToggleButton toggle;
};
}

void LoboEditor::showSettings()
{
    juce::Component::SafePointer<LoboEditor> safe (this);
    auto box = std::make_unique<SettingsBox> (helpOn, [safe] (bool value)
    {
        if (safe == nullptr) return;
        safe->helpOn = value;
        safe->settings.setValue ("help", value);
        safe->settings.saveIfNeeded();
    });
    box->setLookAndFeel (&look);
    juce::CallOutBox::launchAsynchronously (std::move (box), getLocalArea (&canvas, juce::Rectangle<int> (1142, 54, 48, 46)), this);
}
