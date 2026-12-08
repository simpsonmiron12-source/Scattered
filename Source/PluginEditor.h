#pragma once

#include "PluginProcessor.h"
#include "gui/Theme.h"
#include "gui/Layout.h"
#include "gui/Widgets.h"
#include "gui/DevMode.h"
#include "gui/Randomizer.h"
#include "gui/Widgets2.h"

// Shown over the pages when the 30-day trial has ended.
class TrialOverlay : public juce::Component
{
public:
    TrialOverlay();
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::TextButton activate { "ENTER LICENSE KEY" }, getKey { "GET A FREE KEY" };
};

// Everything you see, laid out on a fixed 1280 x 800 canvas. The editor scales it.
class MainPanel : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit MainPanel (ScatteredAudioProcessor&);
    ~MainPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void setDevMode (bool on);
    static bool isDevBuild();

private:
    void timerCallback() override;
    void showPage (int index);
    void buildHeader();
    void buildFooter();
    void buildOrbit();
    void buildNebula();
    void buildCorona();
    void buildPulsar();
    void refreshPresetBox();
    void savePresetDialog();
    void showLicenseDialog();
    void startActivation (const juce::String& key);
    void loadLayouts();
    void addDice (Page& page, const juce::String& id, sc::Section s, juce::Rectangle<int> r);
    void showBrowser (bool show);

    ScatteredAudioProcessor& proc;
    theme::LookAndFeel lnf;
    // Open dialogs, tracked so the destructor can close them before the window (and its LookAndFeel) goes away.
    juce::ScopedMessageBox messageBox;
    juce::Array<juce::Component::SafePointer<juce::AlertWindow>> dialogs;
    LayoutStore layout;
    juce::TooltipWindow tooltips { this, 600 };

    Page header { "header", layout }, footer { "footer", layout }, orbit { "orbit", layout }, nebula { "nebula", layout }, corona { "corona", layout },
         pulsar { "pulsar", layout }, modPage { "mod", layout };
    std::array<Page*, 5> pages { &orbit, &nebula, &corona, &pulsar, &modPage };
    std::array<juce::TextButton, 5> tabs;
    int currentPage = 0;

    juce::TextButton presetName;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, licenseBadge, devBtn { "DEV" };
    std::unique_ptr<LevelMeter> outMeter;

    // Pulsar controls that are shown or hidden by each rhythm's type
    // Controls that only show in a certain state (selected stage, rhythm, FX slot, tab, rhythm type).
    std::vector<std::pair<juce::Component*, std::function<bool()>>> conditional;
    void when (juce::Component& c, std::function<bool()> f) { conditional.push_back ({ &c, std::move (f) }); }
    struct TabBtn { juce::TextButton* button; std::function<bool()> on; };
    std::vector<TabBtn> tabButtons;
    juce::TextButton& tabButton (Page& page, const juce::String& id, const juce::String& text, juce::Rectangle<int> r, juce::Colour c,
                                 std::function<void()> click, std::function<bool()> on);
    void buildSidebar (Page& page, sc::Section s, juce::Colour c);
    void buildModPanel (Page& page, sc::Section s, int env, int x, int y, juce::Colour c);
    void buildXyArea (Page& page, sc::Section s, juce::Colour c);
    int coronaStage = 0, coronaSideTab = 0, pulsarRhythm = 0, pulsarSlot = 0;
    std::array<int, 4> xyTab {};
    Caption* fxEditorTitle = nullptr;

    DevOverlay overlay { layout };
    DevToolbar devBar { overlay, layout };
    bool devMode = false;
    TrialOverlay trialOverlay;
    PresetBrowser browser { proc };
    std::vector<ReadoutPane*> readouts;
    int presetListVersion = -1;
    juce::Image skyCache;
};

class ScatteredAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ScatteredAudioProcessorEditor (ScatteredAudioProcessor&);
    ~ScatteredAudioProcessorEditor() override = default;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (theme::sky); }

private:
    ScatteredAudioProcessor& proc;
    MainPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScatteredAudioProcessorEditor)
};
