#pragma once
#include "PluginProcessor.h"
#include "UI/Controls.h"

class LoboEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int artW = 1536, artH = 1024;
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
    juce::TooltipWindow tooltips { this, 900 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoboEditor)
};
