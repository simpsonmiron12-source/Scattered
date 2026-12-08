#pragma once
// Scattered - GUI v3 building blocks: spectrum with stage bands, width display, segmented choices,
// rhythm orbs, FX chain rows, power switches and vertical meters.

#include "Widgets.h"
#include <juce_dsp/juce_dsp.h>

// Round power switch bound to a bool parameter.
class PowerToggle : public juce::Button
{
public:
    PowerToggle (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour c);
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::Colour colour;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

// Segmented buttons for a choice parameter (e.g. LFO / Step / Sidechain).
class ChoiceSegment : public juce::Component, private juce::Timer
{
public:
    ChoiceSegment (ScatteredAudioProcessor& p, const juce::String& paramId, juce::StringArray labels, juce::Colour c);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void timerCallback() override { if (! isShowing()) return; const int v = (int) raw->load(); if (v != shown) { shown = v; repaint(); } }
    juce::RangedAudioParameter* param; std::atomic<float>* raw; juce::StringArray labels; juce::Colour colour; int shown = -1;
};

// Output spectrum with the three Corona stage bands drawn over it. Drag a band's edges to set Low/High; click a band to select it.
class SpectrumView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    SpectrumView (ScatteredAudioProcessor& p, std::function<int()> getStage, std::function<void (int)> setStage);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    float xForFreq (float f) const;
    float freqForX (float x) const;
    ScatteredAudioProcessor& proc;
    std::function<int()> stage; std::function<void (int)> select;
    juce::dsp::FFT fft { 11 };
    std::array<float, 4096> buffer {};
    std::array<float, 1024> smooth {};
    juce::RangedAudioParameter* dragParam = nullptr;
};

// Stereo picture for a Corona stage's Sides + Width.
class WidthView : public juce::Component, private juce::Timer
{
public:
    WidthView (ScatteredAudioProcessor& p, std::function<int()> getStage) : proc (p), stage (std::move (getStage)) { startTimerHz (15); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { if (! isShowing()) return; repaint(); }
    ScatteredAudioProcessor& proc; std::function<int()> stage;
};

// A Pulsar rhythm as an orb: type icon, rate, live value ring, power switch. Click to edit it; drag its number onto a knob.
class RhythmOrb : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    RhythmOrb (ScatteredAudioProcessor& p, int rhythm, std::function<void (int)> onSelect, std::function<int()> selected);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override { if (! isShowing()) return; repaint(); }
    ScatteredAudioProcessor& proc; int r;
    std::function<void (int)> onSelect; std::function<int()> selected;
    std::atomic<float>* typeRaw; std::atomic<float>* rateRaw; std::atomic<float>* onRaw;
    ModSourceChip chip;
    PowerToggle power;
};

// One row of an FX chain: module name (click to change), power switch, click the row to edit its knobs below.
class FxSlotRow : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    FxSlotRow (ScatteredAudioProcessor& p, const juce::String& prefix, int section, juce::Colour c, int slotId,
               std::function<void (int)> onSelect, std::function<int()> selected);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override { if (! isShowing()) return; repaint(); }
    ScatteredAudioProcessor& proc; juce::Colour colour; int id;
    std::function<void (int)> onSelect; std::function<int()> selected;
    FxTypeButton type;
    PowerToggle power;
};

// Vertical meter with a dB readout underneath.
class VMeter : public juce::Component, private juce::Timer
{
public:
    VMeter (std::function<float()> src, juce::String label) : source (std::move (src)), name (std::move (label)) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { if (! isShowing()) return; const float v = juce::jmax (source(), shown * 0.9f); if (std::abs (v - shown) > 0.002f) { shown = v; repaint(); } }
    std::function<float()> source; juce::String name; float shown = 0;
};
