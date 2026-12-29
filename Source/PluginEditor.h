#pragma once
#include "PluginProcessor.h"
#include "UI/EchoPanel.h"
#include "UI/FxPanel.h"

class LoboEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int artW = 1536, artH = 1100;
    explicit LoboEditor (LoboProcessor&);
    ~LoboEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }

private:
    struct Canvas : juce::Component
    {
        explicit Canvas (LoboEditor& e) : editor (e) {}
        void paint (juce::Graphics& g) override { editor.paintCanvas (g); }
        LoboEditor& editor;
    };

    void paintCanvas (juce::Graphics&);
    void timerCallback() override;
    void showPresetMenu();
    void askPresetName();
    void showExtras (juce::Rectangle<int>, const juce::String&, const juce::StringArray&, const juce::String& footer = {});

    LoboProcessor& processor;
    ui::LookAndFeel look;
    Canvas canvas { *this };
    juce::OwnedArray<juce::Component> controls;
    std::unique_ptr<juce::AlertWindow> dialog;
    juce::Image background;
    std::array<float, 2> vu { -20.0f, -20.0f };
    juce::String shownName;
    bool shownFavourite = false, ready = false;
    void updateHelp();
    void showSettings();
    std::unique_ptr<ui::EchoPanel> echoPanel;
    std::unique_ptr<ui::FxPanel> fxPanel;
    std::unique_ptr<ui::ChainBar> chainBar;
    void openModule (const ui::ModuleSpec&);
    ui::Help help;
    juce::PropertiesFile settings;
    juce::Component* hovered = nullptr;
    juce::uint32 hoverStart = 0;
    bool helpOn = true, bypassShown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoboEditor)
};
