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

    for (int m = 0; m < Chain::slots; ++m)
    {
        auto* card = cards.add (new ModuleCard (s, m, &canvas));
        card->onOpen = [this] (ModuleCard& c) { openModule (moduleSpecs()[(size_t) c.module]); };
        card->onDragMove = [this] (ModuleCard& c) { layoutCards (true, c.module, slotUnder (c)); };
        card->onDrop = [this] (ModuleCard& c)
        {
            const auto order = processor.chain.get();
            const int from = (int) (std::find (order.begin(), order.end(), c.module) - order.begin()), to = slotUnder (c);
            if (from != to) { processor.chain.move (from, to); processor.presets.setModified(); }
            layoutCards (true);
        };
        canvas.addAndMakeVisible (card);
    }
    layoutCards (false);

    constexpr int dy = 156; // the bottom strip sits lower than in the first artwork
    knob (params::toneBass, 537, 846 + dy, 28);      knob (params::toneLowMid, 643, 845 + dy, 28); knob (params::toneMid, 752, 847 + dy, 28);
    knob (params::toneHighMid, 857, 845 + dy, 28);   knob (params::toneTreble, 964, 846 + dy, 28);
    knob (params::masterMix, 1310, 70, 34);
    knob (params::magnitude, 1170, 850 + dy, 64)->setComponentID ("big");

    add (new Lamp (s, params::bypass, 1339, 790 + dy, false, { 1312, 762 + dy, 186, 56 }));
    add (new Lamp (s, params::oversample, 1340, 851 + dy, false, { 1312, 823 + dy, 186, 56 }));
    add (new Lamp (s, params::hq, 1340, 912 + dy, false, { 1312, 884 + dy, 186, 56 }));

    auto& presets = processor.presets;
    add (new Hotspot ({ 546, 50, 42, 54 }, [&presets] { presets.step (-1); }, "Previous preset"));
    add (new Hotspot ({ 946, 50, 42, 54 }, [&presets] { presets.step (1); }, "Next preset"));
    add (new Hotspot ({ 592, 52, 350, 50 }, [this] { showPresetMenu(); }, "Presets"));
    add (new Hotspot ({ 1017, 54, 48, 46 }, [this] { askPresetName(); }, "Save preset"));
    add (new Hotspot ({ 1085, 54, 48, 46 }, [this] { processor.presets.toggleFavourite(); canvas.repaint(); }, "Favourite"));

    add (new Hotspot ({ 70, 16, 440, 122 }, [this]
    {
        showExtras ({ 70, 16, 440, 122 }, "INPUT / OUTPUT", { params::inGain, params::outGain, params::width });
    }, "Input, output and about"));

    // gear button (settings) next to the heart
    add (new Hotspot ({ 1440, 54, 48, 46 }, [this] { showSettings(); }, "settings"));
    add (new Hotspot ({ 1142, 54, 48, 46 }, [this] { showGenerator(); }, "generator"));
    // the screw next to TONE opens the Echo panel
    echoPanel = std::make_unique<EchoPanel> (processor, &canvas);
    add (new Hotspot ({ 830, 894, 42, 42 }, [this] { openModule (moduleSpecs()[Chain::echo]); }, "echo"));
    fxPanel = std::make_unique<FxPanel> (processor, &canvas);
    canvas.addChildComponent (*fxPanel);
    canvas.addChildComponent (*echoPanel);
    canvas.addChildComponent (help);

    // Help texts, matched by position (same order everywhere on the artwork).
    const std::pair<juce::Point<int>, const char*> texts[] = {
        { { 537, 1002 }, "Bass: graves (100 Hz)." }, { { 643, 1001 }, "Low Mid: medios graves (300 Hz)." },
        { { 752, 1003 }, "Mid: medios (1 kHz)." }, { { 857, 1001 }, "High Mid: medios agudos (3,5 kHz)." },
        { { 964, 1002 }, "Treble: agudos (9 kHz)." }, { { 1310, 70 }, "Mix general: sonido original frente a procesado." },
        { { 1170, 1006 }, "Magnitude: intensidad de los módulos." }, { { 1405, 946 }, "Bypass: oye la señal sin efecto." },
        { { 1405, 1007 }, "Oversample: menos aliasing en la distorsión." }, { { 1405, 1068 }, "HQ: oversampling 4x (usa más CPU)." },
        { { 567, 77 }, "Preset anterior." }, { { 967, 77 }, "Preset siguiente." }, { { 767, 77 }, "Lista de presets." },
        { { 1041, 77 }, "Guardar preset." }, { { 1109, 77 }, "Marcar como favorito." }, { { 1464, 77 }, "Configuración." }, { { 1166, 77 }, "Generador de ideas." },
        { { 851, 915 }, "Echo: abre el panel de eco (va al final de la señal)." }, { { 290, 77 }, "Input, Output y Width." } };
    for (auto* c : controls)
        for (auto& [point, text] : texts)
            if (c->getBounds().getCentre().getDistanceFrom (point) < 8)
                c->getProperties().set ("help", juce::String::fromUTF8 (text));

    setResizable (true, true);
    setResizeLimits (artW / 2, artH / 2, artW, artH);
    getConstrainer()->setFixedAspectRatio ((double) artW / artH);
    const int w = juce::jlimit (artW / 2, artW, (int) s.state.getProperty ("uiWidth", 1040));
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
        const juce::Point<float> pivot (i == 0 ? 148.0f : 349.0f, 1054.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (i == 0 ? 62 : 262, 942, 174, 106);
        g.setColour (juce::Colour (0xff1a0d04));
        g.drawLine ({ pivot, pivot.getPointOnCircumference (96.0f, juce::degreesToRadians (angle)) }, 2.6f);
    }
    if (bypassShown) // meters switched off
    {
        g.setColour (juce::Colour (0xdd0c0703));
        for (float x : { 55.0f, 255.0f }) g.fillRoundedRectangle (x, 934.0f, 185.0f, 120.0f, 14.0f);
    }

    // gear and idea-generator buttons, in the style of the artwork's metal keys
    for (float x : { 1143.0f, 1441.0f })
    {
        g.setColour (juce::Colour (0xffc3ae86)); g.fillRoundedRectangle (x, 55.0f, 46.0f, 45.0f, 7.0f);
        g.setColour (juce::Colour (0xff2a1c0e)); g.drawRoundedRectangle (x, 55.0f, 46.0f, 45.0f, 7.0f, 3.0f);
    }
    const juce::Point<float> gear (1464.0f, 77.5f);
    for (int t = 0; t < 8; ++t)
        g.drawLine ({ gear.getPointOnCircumference (7.0f, (float) t * 0.7854f), gear.getPointOnCircumference (14.0f, (float) t * 0.7854f) }, 5.0f);
    g.drawEllipse (gear.x - 7.0f, gear.y - 7.0f, 14.0f, 14.0f, 4.5f);

    juce::Path clef; // treble clef
    clef.startNewSubPath (-4.0f, 14.0f);
    clef.cubicTo (-5.0f, 20.0f, 4.0f, 21.0f, 3.5f, 14.0f);
    clef.lineTo (-1.5f, -10.0f);
    clef.cubicTo (-4.0f, -19.0f, 5.0f, -23.0f, 5.0f, -14.0f);
    clef.cubicTo (5.0f, -6.0f, -10.0f, -3.0f, -9.0f, 5.0f);
    clef.cubicTo (-8.0f, 13.0f, 10.0f, 13.0f, 9.0f, 4.0f);
    clef.cubicTo (8.0f, -3.0f, -4.0f, -2.0f, -3.0f, 4.0f);
    clef.quadraticTo (-2.0f, 8.0f, 2.0f, 7.0f);
    g.strokePath (clef, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::scale (0.95f).translated (1166.0f, 78.0f));
    g.fillEllipse (1160.0f, 89.0f, 6.0f, 6.0f);

    // Echo screw
    const auto screw = juce::ImageCache::getFromMemory (BinaryData::screw_png, BinaryData::screw_pngSize);
    ui::lamp (g, { 851.0f, 915.0f }, 12.0f);
    g.drawImage (screw, { 833.0f, 897.0f, 36.0f, 36.0f });
    g.setColour (juce::Colour (0xffc3b08a));
    g.fillRoundedRectangle (873.0f, 902.0f, 58.0f, 27.0f, 4.0f);
    g.setColour (juce::Colour (0xff1c130a));
    g.drawRoundedRectangle (873.0f, 902.0f, 58.0f, 27.0f, 4.0f, 2.0f);
    g.setFont (ui::font (19.0f));
    g.drawText ("ECHO", 873, 902, 58, 27, juce::Justification::centred);
}

void LoboEditor::timerCallback()
{
    updateHelp();
    if (processor.chain.get() != placed && ! std::any_of (cards.begin(), cards.end(), [] (auto* c) { return c->isBeingDragged(); }))
        layoutCards (true);
    const bool bypassed = processor.apvts.getRawParameterValue (params::bypass)->load() > 0.5f;
    if (bypassed != bypassShown)
    {
        bypassShown = bypassed;
        if (bypassed) vu = { -20.0f, -20.0f };
        canvas.repaint (50, 928, 400, 130);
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
            canvas.repaint (i == 0 ? 62 : 262, 942, 174, 106);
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

void LoboEditor::showGenerator()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("Generador de ideas");
    const auto names = PresetManager::vibes();
    menu.addItem (100, juce::String::fromUTF8 ("Sorpréndeme"));
    menu.addSeparator();
    for (int i = 0; i < names.size(); ++i) menu.addItem (i + 1, names[i]);

    juce::Component::SafePointer<LoboEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (canvas.localAreaToGlobal (juce::Rectangle<int> (1142, 54, 48, 46))),
        [safe, count = names.size()] (int r)
        {
            if (safe == nullptr || r == 0) return;
            safe->processor.presets.generate (r == 100 ? juce::Random::getSystemRandom().nextInt (count) : r - 1);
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

int LoboEditor::slotUnder (const ui::ModuleCard& card)
{
    int best = 0;
    for (int i = 1; i < Chain::slots; ++i)
        if (card.getPosition().getDistanceFrom (ui::ModuleCard::slot (i)) < card.getPosition().getDistanceFrom (ui::ModuleCard::slot (best)))
            best = i;
    return best;
}

// Puts every box in its place; while dragging, the others make room for the moving one.
void LoboEditor::layoutCards (bool animate, int dragged, int target)
{
    placed = processor.chain.get();
    std::vector<int> order (placed.begin(), placed.begin() + Chain::slots);
    if (dragged >= 0)
    {
        order.erase (std::find (order.begin(), order.end(), dragged));
        order.insert (order.begin() + target, dragged);
    }
    auto& animator = juce::Desktop::getInstance().getAnimator();
    for (int i = 0; i < Chain::slots; ++i)
    {
        auto* card = cards[order[(size_t) i]];
        if (card->module == dragged) continue;
        const auto bounds = card->getBounds().withPosition (ui::ModuleCard::slot (i));
        if (! animate) card->setBounds (bounds);
        else if (animator.getComponentDestination (card) != bounds) animator.animateComponent (card, bounds, 1.0f, 140, false, 1.0, 1.0);
    }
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
    juce::CallOutBox::launchAsynchronously (std::move (box), getLocalArea (&canvas, juce::Rectangle<int> (1440, 54, 48, 46)), this);
}
