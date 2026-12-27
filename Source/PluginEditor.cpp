#include "PluginEditor.h"

LoboEditor::LoboEditor (LoboProcessor& p) : AudioProcessorEditor (p), processor (p)
{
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

    // Module name plates open the extra controls.
    auto plate = [&] (juce::Rectangle<int> r, juce::String title, juce::StringArray ids)
    {
        add (new Hotspot (r, [this, r, title, ids] { showExtras (r, title, ids); }, title + ": more controls"));
    };
    plate ({ 104, 178, 156, 38 }, "NOISE", { params::noiseDucking, params::noisePost });
    plate ({ 606, 178, 184, 38 }, "WOBBLE", { params::wobbleRate, params::wobbleStereo });
    plate ({ 1094, 178, 188, 38 }, "DISTORT", { params::distortMix, params::distortLo, params::distortHi });
    plate ({ 104, 466, 172, 38 }, "DIGITAL", { params::digitalMix, params::digitalSmooth });
    plate ({ 606, 466, 144, 38 }, "SPACE", { params::spaceLo, params::spaceHi });
    plate ({ 1096, 466, 190, 38 }, "MAGNETIC", { params::magneticMix, params::magneticDropouts, params::magneticStereo });
    add (new Hotspot ({ 70, 16, 440, 122 }, [this]
    {
        showExtras ({ 70, 16, 440, 122 }, "LOBO TONE DESIGNER", { params::inGain, params::outGain, params::width },
                    juce::String::fromUTF8 ("Creado por Anderson El Lobo \xc3\x81lvarez"));
    }, "Input, output and about"));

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
}

void LoboEditor::timerCallback()
{
    const std::array<float, 2> level { processor.levelL.load(), processor.levelR.load() };
    for (int i = 0; i < 2; ++i)
    {
        const float target = juce::jlimit (-20.0f, 3.0f, juce::Decibels::gainToDecibels (level[(size_t) i], -80.0f) + 18.0f);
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
