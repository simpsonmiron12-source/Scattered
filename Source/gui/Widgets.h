#pragma once
// Scattered - controls and displays used on the pages.

#include "../PluginProcessor.h"
#include "Theme.h"

using APVTS = juce::AudioProcessorValueTreeState;

// Right-click modulation menu shared by every knob.
void showModMenu (ScatteredAudioProcessor& proc, int paramIndex, juce::Component* target);
juce::Colour modSourceColour (int section, int source);

//==============================================================================
class PanelBox : public juce::Component
{
public:
    PanelBox (juce::String t, juce::Colour c) : title (std::move (t)), accent (c) { setInterceptsMouseClicks (false, false); setBufferedToImage (true); }
    void paint (juce::Graphics& g) override { theme::paintPanel (g, getLocalBounds().toFloat(), accent, title); }
private:
    juce::String title; juce::Colour accent;
};

class Caption : public juce::Component
{
public:
    Caption (juce::String t, juce::Colour c, float size = 13.0f, bool bold = true) : text (std::move (t)), colour (c), fontSize (size), isBold (bold) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { g.setColour (colour); g.setFont (theme::font (fontSize, isBold)); g.drawFittedText (text, getLocalBounds(), juce::Justification::centredLeft, 2); }
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
private:
    juce::String text; juce::Colour colour; float fontSize; bool isBold;
};

//==============================================================================
// A modulation source you drag onto a knob ("+" chip): Env 1/2, Macro 1/2, Rhythm 1-4, XY axes.
class ModSourceChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModSourceChip (int section, int source, juce::String text);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    static juce::String describe (int section, int source) { return "mod:" + juce::String (section) + ":" + juce::String (source); }
private:
    int section, source; juce::String label;
};

//==============================================================================
class ParamKnob : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override  { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    ParamKnob (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour accent);
    ~ParamKnob() override;

    // Turns this knob into generic FX slot knob k (0..5) whose meaning depends on the slot's type parameter.
    void setFxSlot (const juce::String& typeParamId, int section, int k);

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

private:
    struct KnobSlider : public juce::Slider
    {
        std::function<void()> onRightClick;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; } juce::Slider::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) juce::Slider::mouseUp (e); }
    };
    // The coloured dots beside a modulated knob: drag one up/down for depth, Shift-drag to move its zero point,
    // right-click for bipolar / unipolar / remove. These are also how macro ranges are set.
    class ModDots : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ModDots (ScatteredAudioProcessor& p, int paramIndex) : proc (p), index (paramIndex) { setTooltip ("Drag: depth.  Shift-drag: zero point.  Right-click: options."); }
        void paint (juce::Graphics&) override;
        bool hitTest (int x, int y) override { return dotAt ({ x, y }) >= 0; }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
    private:
        std::vector<int> entries() const;
        juce::Point<int> dotCentre (int i) const { return { getWidth() - 7, 7 + i * 12 }; }
        int dotAt (juce::Point<int> p) const;
        ScatteredAudioProcessor& proc;
        int index, dragEntry = -1;
        float startDepth = 0, startOffset = 0;
    };

    void timerCallback() override;
    void poll();
    void refreshText();
    juce::String textFor (double sliderValue) const;
    bool modulatable() const;

    ScatteredAudioProcessor& proc;
    juce::RangedAudioParameter* param = nullptr;
    int index = -1;
    bool dropHover = false;
    KnobSlider slider;
    std::unique_ptr<ModDots> dots;
    juce::Label nameLabel, valueLabel;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
    std::atomic<float>* fxTypeRaw = nullptr;
    int fxSection = 0, fxK = -1, lastFxType = -1, lastModVersion = -1;
    juce::int64 lastModSig = -1;
    juce::Colour colour;
};

class ParamToggle : public juce::TextButton
{
public:
    ParamToggle (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour accent, const juce::String& text = {});
private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (ScatteredAudioProcessor& p, const juce::String& paramId);
private:
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

// Picks an FX slot's module; choosing one also loads that module's default settings into the slot's six knobs.
class FxTypeButton : public juce::TextButton, private juce::Timer
{
public:
    FxTypeButton (ScatteredAudioProcessor& p, const juce::String& slotPrefix, int section, juce::Colour accent);
private:
    void timerCallback() override;
    void choose();
    ScatteredAudioProcessor& proc;
    juce::String prefix; int section;
    std::atomic<float>* raw = nullptr;
};

//==============================================================================
class EnvEditor : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    EnvEditor (ScatteredAudioProcessor& p, int envIndex, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    void timerCallback() override { if (! isShowing()) return; if (dragNode < 0 && dragCurve < 0) shape = proc.getEnvShape (env); repaint(); }
    juce::Rectangle<float> graph() const;
    juce::Point<float> toScreen (float x, float y) const;
    int hitNode (juce::Point<float>) const;
    void commit() { proc.setEnvShape (env, shape); }
    void loadShapeFile (const juce::File&);
    void saveShapeDialog();
    static juce::File shapesFolder();

    ScatteredAudioProcessor& proc;
    int env;
    juce::Colour colour;
    sc::EnvShape shape;
    int dragNode = -1, dragCurve = -1;
    float curveStart = 0, yStart = 0;
    juce::TextButton shapesBtn { "Shapes" }, randomBtn { "Random" }, clearBtn { "Clear" };
    sc::Rng rng { 4242 };
};

class StepEditor : public juce::Component, private juce::Timer
{
public:
    StepEditor (ScatteredAudioProcessor& p, int rhythmIndex);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { draw (e); }
    void mouseDrag (const juce::MouseEvent& e) override { draw (e); }
private:
    void timerCallback() override;
    void draw (const juce::MouseEvent&);
    juce::Rectangle<float> graph() const;
    ScatteredAudioProcessor& proc;
    int r;
    sc::StepPattern pattern;
    juce::TextButton randomBtn { "Random" }, clearBtn { "Clear" };
    std::atomic<float>* typeRaw; std::atomic<float>* stepsRaw; std::atomic<float>* shapeRaw;
    sc::Rng rng { 777 };
};

class XYPad : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    XYPad (ScatteredAudioProcessor& p, const juce::String& xParam, const juce::String& yParam, bool circular, juce::Colour accent,
           juce::String xName, juce::String yName);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override { if (! isShowing()) return; repaint(); }
    void setFrom (juce::Point<float>);
    juce::RangedAudioParameter* px; juce::RangedAudioParameter* py;
    bool circle; juce::Colour colour; juce::String xLabel, yLabel;
};

class GravityWell : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit GravityWell (ScatteredAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    void moveTo (juce::Point<float>);
    struct Particle { juce::Point<float> pos, vel; float life, maxLife; bool hot; };
    ScatteredAudioProcessor& proc;
    juce::RangedAudioParameter* px; juce::RangedAudioParameter* py;
    std::vector<Particle> parts;
    juce::Random rng;
    int lastFlash = 0; float flash = 0;
};

class DistortionView : public juce::Component, private juce::Timer
{
public:
    DistortionView (ScatteredAudioProcessor& p, int stage);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { if (! isShowing()) return; repaint(); }
    ScatteredAudioProcessor& proc; int stage;
    std::atomic<float>* typeRaw; std::atomic<float>* shapeRaw; std::atomic<float>* driveRaw;
};

class LevelMeter : public juce::Component, private juce::Timer
{
public:
    LevelMeter (std::function<float()> src, juce::Colour c) : source (std::move (src)), colour (c) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { if (! isShowing()) return; const float v = source(); if (std::abs (v - shown) > 0.002f) { shown = v; repaint(); } }
    std::function<float()> source; juce::Colour colour; float shown = 0;
};

//==============================================================================
class ModMatrixView : public juce::Component, private juce::Timer
{
public:
    explicit ModMatrixView (ScatteredAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void rebuild();
    void refillSources();
    void refillTargets();
    ScatteredAudioProcessor& proc;
    int shownVersion = -1;
    juce::ComboBox section, source, target;
    juce::TextButton addBtn { "Add" }, clearAll { "Clear all" };
    std::vector<int> targetIndices;
    juce::Viewport viewport;
    juce::Component list;
    struct Row
    {
        juce::Label text; juce::Slider depth; juce::TextButton bipolar { "Bipolar" }, del { "X" };
    };
    std::vector<std::unique_ptr<Row>> rows;
};

//==============================================================================
// Small chevron that shows the direction audio flows between modules.
class FlowArrow : public juce::Component
{
public:
    explicit FlowArrow (juce::Colour c) : colour (c) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float cx = r.getCentreX(), cy = r.getCentreY(), s = juce::jmin (r.getWidth(), r.getHeight()) * 0.35f;
        juce::Path p; p.startNewSubPath (cx - s * 0.5f, cy - s); p.lineTo (cx + s * 0.5f, cy); p.lineTo (cx - s * 0.5f, cy + s);
        g.setColour (colour.withAlpha (0.8f));
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
private:
    juce::Colour colour;
};

// Compact horizontal parameter slider with its name and value drawn inside (footer master controls).
class ParamHSlider : public juce::Component
{
public:
    ParamHSlider (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour accent);
    void resized() override { slider.setBounds (getLocalBounds()); }
    void paintOverChildren (juce::Graphics&) override;
private:
    juce::Slider slider;
    juce::RangedAudioParameter* param = nullptr;
    juce::String label;
    juce::Colour colour;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// Live view of the grain cloud: recent output level as a waveform band plus the grains in flight.
class GrainScope : public juce::Component, private juce::Timer
{
public:
    explicit GrainScope (ScatteredAudioProcessor& p) : proc (p) { history.fill (0.0f); startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    struct Dot { float x, y, life; };
    ScatteredAudioProcessor& proc;
    std::array<float, 160> history {};
    int head = 0;
    std::vector<Dot> dots;
    juce::Random rng;
};

//==============================================================================
// Shows the name and value of whatever control you're touching (Perform page).
class ReadoutPane : public juce::Component
{
public:
    ReadoutPane() { setInterceptsMouseClicks (false, false); }
    void show (const juce::String& n, const juce::String& v) { name = n; value = v; repaint(); }
    void paint (juce::Graphics&) override;
private:
    juce::String name { "Touch any control" }, value { "-" };
};

//==============================================================================
// Preset browser: categories, search, tags and favourites. Click to load; double-click to load and close.
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (ScatteredAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    std::function<void()> onClose, onLoaded;

private:
    struct Entry { juce::String name, category, tags; bool user; int factoryIndex; };
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void load (int row);

    ScatteredAudioProcessor& proc;
    juce::TextEditor search;
    juce::TextButton closeBtn { "Close" }, saveBtn { "Save as..." }, deleteBtn { "Delete" };
    std::vector<std::unique_ptr<juce::TextButton>> catButtons;
    juce::ListBox list;
    std::vector<Entry> all, shown;
    juce::String category { "All" };
};
