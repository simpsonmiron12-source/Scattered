#include "Widgets2.h"

using namespace sc;

//==============================================================================
PowerToggle::PowerToggle (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour c) : juce::Button (paramId), colour (c)
{
    setClickingTogglesState (true);
    setTooltip ("On / off");
    attachment = std::make_unique<APVTS::ButtonAttachment> (p.apvts, paramId, *this);
}

void PowerToggle::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat();
    const float s = juce::jmin (r.getWidth(), r.getHeight()) - 4.0f;
    r = r.withSizeKeepingCentre (s, s);
    const bool on = getToggleState();
    const auto col = on ? colour : theme::dim.withAlpha (over ? 0.8f : 0.5f);
    juce::Path arc;
    arc.addCentredArc (r.getCentreX(), r.getCentreY(), s * 0.36f, s * 0.36f, 0, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
    g.setColour (col);
    g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine (r.getCentreX(), r.getY() + s * 0.08f, r.getCentreX(), r.getCentreY(), 1.6f);
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.45f), r.getCentreX(), r.getCentreY(), colour.withAlpha (0.0f), r.getRight() + 3.0f, r.getCentreY(), true));
        g.fillEllipse (r.expanded (3.0f));
    }
}

//==============================================================================
ChoiceSegment::ChoiceSegment (ScatteredAudioProcessor& p, const juce::String& paramId, juce::StringArray l, juce::Colour c)
    : param (p.apvts.getParameter (paramId)), raw (p.apvts.getRawParameterValue (paramId)), labels (std::move (l)), colour (c)
{
    startTimerHz (15);
}

void ChoiceSegment::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const int n = labels.size();
    const float w = r.getWidth() / (float) juce::jmax (1, n);
    theme::paintScreen (g, r, 5.0f);
    for (int i = 0; i < n; ++i)
    {
        auto cell = juce::Rectangle<float> (r.getX() + i * w, r.getY(), w, r.getHeight()).reduced (1.5f);
        const bool on = (int) raw->load() == i;
        if (on)
        {
            g.setColour (colour.withAlpha (0.3f)); g.fillRoundedRectangle (cell.expanded (1.5f), 5.0f);
            g.setGradientFill (juce::ColourGradient (colour.brighter (0.35f), 0, cell.getY(), colour.darker (0.3f), 0, cell.getBottom(), false));
            g.fillRoundedRectangle (cell, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (cell.withHeight (cell.getHeight() * 0.45f).reduced (1.0f, 0.5f), 3.0f);
        }
        g.setColour (on ? theme::sky : theme::text);
        g.setFont (theme::font (juce::jlimit (9.5f, 12.0f, cell.getWidth() / 5.2f), true));
        g.drawFittedText (labels[i], cell.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    g.setColour (juce::Colour (0xff2a3366)); g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void ChoiceSegment::mouseDown (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, labels.size() - 1, (int) (e.position.x / (float) getWidth() * (float) labels.size()));
    param->beginChangeGesture(); param->setValueNotifyingHost (param->convertTo0to1 ((float) i)); param->endChangeGesture();
    repaint();
}

//==============================================================================
SpectrumView::SpectrumView (ScatteredAudioProcessor& p, std::function<int()> getStage, std::function<void (int)> setStage)
    : proc (p), stage (std::move (getStage)), select (std::move (setStage))
{
    setTooltip ("Drag a band's edges to set that stage's Low and High. Click a band to edit that stage.");
    startTimerHz (30);
}

float SpectrumView::xForFreq (float f) const { return std::log (juce::jlimit (20.0f, 20000.0f, f) / 20.0f) / std::log (1000.0f) * (float) getWidth(); }
float SpectrumView::freqForX (float x) const { return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, x / (float) getWidth())); }

void SpectrumView::timerCallback()
{
    if (! isShowing()) return;   // hidden page: no work, no repaints
    auto& e = proc.engine;
    const int w = e.scopeWrite.load();
    std::array<float, 4096> frame {};
    for (int i = 0; i < 2048; ++i)
    {
        const float win = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / 2047.0f);
        frame[(size_t) i] = e.scope[(size_t) ((w - 2048 + i) & (ScatteredEngine::kScope - 1))] * win;
    }
    fft.performFrequencyOnlyForwardTransform (frame.data());
    for (int b = 0; b < 1024; ++b)
    {
        const float db = juce::Decibels::gainToDecibels (frame[(size_t) b] / 512.0f, -90.0f);
        smooth[(size_t) b] = juce::jmax (db, smooth[(size_t) b] - 1.5f);
    }
    repaint();
}

void SpectrumView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    theme::paintScreen (g, r, 8.0f);
    g.setFont (theme::font (11.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colour (0xff161b3d)); g.drawVerticalLine ((int) x, 14.0f, r.getBottom());
        g.setColour (theme::dim.withAlpha (0.7f));
        g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) x - 20, 0, 40, 14, juce::Justification::centred);
    }
    // spectrum line
    juce::Path spec;
    const double sr = juce::jmax (1.0, proc.getSampleRate());
    bool started = false;
    for (int b = 1; b < 1024; ++b)
    {
        const float f = (float) (b * sr / 2048.0);
        if (f < 20.0f || f > 20000.0f) continue;
        const float y = juce::jmap (smooth[(size_t) b], -90.0f, 0.0f, r.getBottom() - 4.0f, 18.0f);
        if (! started) { spec.startNewSubPath (xForFreq (f), y); started = true; } else spec.lineTo (xForFreq (f), y);
    }
    if (started)
    {
        juce::Path fill (spec); fill.lineTo (r.getRight(), r.getBottom()); fill.lineTo (r.getX(), r.getBottom()); fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (theme::text.withAlpha (0.12f), 0, 18, theme::text.withAlpha (0.0f), 0, r.getBottom(), false));
        g.fillPath (fill);
        g.setColour (theme::text.withAlpha (0.65f)); g.strokePath (spec, juce::PathStrokeType (1.0f));
    }
    // stage bands
    const int sel = stage();
    for (int s = 0; s < 3; ++s)
    {
        const juce::String pre = "c.s" + juce::String (s + 1);
        const bool on = proc.apvts.getRawParameterValue (pre + ".on")->load() >= 0.5f;
        const float lo = proc.apvts.getRawParameterValue (pre + ".low")->load(), hi = proc.apvts.getRawParameterValue (pre + ".high")->load();
        const float x0 = xForFreq (lo), x1 = xForFreq (hi);
        const auto col = theme::corona.withRotatedHue (-0.04f * (float) s);
        const float top = 18.0f + s * 6.0f;
        g.setColour (col.withAlpha (s == sel ? 0.16f : (on ? 0.06f : 0.02f)));
        g.fillRect (juce::Rectangle<float> (x0, top, juce::jmax (2.0f, x1 - x0), r.getBottom() - top));
        g.setColour (col.withAlpha (on ? (s == sel ? 1.0f : 0.5f) : 0.2f));
        g.fillRect (x0 - 1.5f, top, 3.0f, r.getBottom() - top);
        g.fillRect (x1 - 1.5f, top, 3.0f, r.getBottom() - top);
        g.setFont (theme::font (11.0f, true));
        g.drawText ("STAGE " + juce::String (s + 1), juce::Rectangle<float> (x0 + 4, top + 2, 70, 14), juce::Justification::centredLeft);
        if (s == sel)
        {
            g.setColour (col);
            g.drawText (ScatteredAudioProcessor::formatValue (ParamTable::get()[pidx ((pre + ".low").toStdString())], lo),
                        juce::Rectangle<float> (x0 + 4, r.getBottom() - 16, 80, 14), juce::Justification::centredLeft);
            g.drawText (ScatteredAudioProcessor::formatValue (ParamTable::get()[pidx ((pre + ".high").toStdString())], hi),
                        juce::Rectangle<float> (x1 - 84, r.getBottom() - 16, 80, 14), juce::Justification::centredRight);
        }
    }
    g.setColour (juce::Colour (0xff222a55)); g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    dragParam = nullptr;
    const int sel = stage();
    const juce::String pre = "c.s" + juce::String (sel + 1);
    const float lo = xForFreq (proc.apvts.getRawParameterValue (pre + ".low")->load()), hi = xForFreq (proc.apvts.getRawParameterValue (pre + ".high")->load());
    if (std::abs (e.position.x - lo) < 8) dragParam = proc.apvts.getParameter (pre + ".low");
    else if (std::abs (e.position.x - hi) < 8) dragParam = proc.apvts.getParameter (pre + ".high");
    if (dragParam != nullptr) { dragParam->beginChangeGesture(); return; }
    // click inside a band: select that stage (the narrowest band under the mouse wins)
    int best = -1; float bestW = 1e9f;
    for (int s = 0; s < 3; ++s)
    {
        const juce::String p = "c.s" + juce::String (s + 1);
        const float a = xForFreq (proc.apvts.getRawParameterValue (p + ".low")->load()), b = xForFreq (proc.apvts.getRawParameterValue (p + ".high")->load());
        if (e.position.x >= a && e.position.x <= b && b - a < bestW) { best = s; bestW = b - a; }
    }
    if (best >= 0) select (best);
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragParam == nullptr) return;
    dragParam->setValueNotifyingHost (dragParam->convertTo0to1 (freqForX (e.position.x)));
    proc.postReadout (dragParam->getName (40), dragParam->getCurrentValueAsText());
}

void SpectrumView::mouseUp (const juce::MouseEvent&) { if (dragParam != nullptr) dragParam->endChangeGesture(); dragParam = nullptr; }

//==============================================================================
void WidthView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const juce::String pre = "c.s" + juce::String (stage() + 1);
    const float sides = proc.apvts.getRawParameterValue (pre + ".sides")->load();
    const float width = proc.apvts.getRawParameterValue (pre + ".width")->load();
    const float spread = juce::jlimit (0.05f, 1.0f, 0.35f + sides * 0.3f + width * 0.35f);
    const juce::Point<float> base (r.getCentreX(), r.getBottom() - 4.0f);
    const float len = juce::jmin (r.getHeight() - 8.0f, r.getWidth() * 0.5f);
    juce::Path arc; arc.addCentredArc (base.x, base.y, len, len, 0, -1.3f, 1.3f, true);
    g.setColour (juce::Colour (0xff1c2246)); g.strokePath (arc, juce::PathStrokeType (1.0f));
    juce::Path cone;
    cone.startNewSubPath (base);
    cone.addCentredArc (base.x, base.y, len, len, 0, -1.3f * spread, 1.3f * spread, false);
    cone.closeSubPath();
    g.setGradientFill (juce::ColourGradient (theme::corona.withAlpha (0.55f), base.x, base.y, theme::corona.withAlpha (0.08f), base.x, base.y - len, false));
    g.fillPath (cone);
    g.setColour (theme::corona); g.strokePath (cone, juce::PathStrokeType (1.5f));
    g.fillEllipse (base.x - 4, base.y - 4, 8, 8);
}

//==============================================================================
RhythmOrb::RhythmOrb (ScatteredAudioProcessor& p, int rhythm, std::function<void (int)> sel, std::function<int()> isSel)
    : proc (p), r (rhythm), onSelect (std::move (sel)), selected (std::move (isSel)),
      chip (SecPulsar, rhythm, juce::String (rhythm + 1)), power (p, "p.r" + juce::String (rhythm + 1) + ".on", theme::pulsar)
{
    const juce::String pre = "p.r" + juce::String (r + 1);
    typeRaw = proc.apvts.getRawParameterValue (pre + ".type");
    rateRaw = proc.apvts.getRawParameterValue (pre + ".rate");
    onRaw = proc.apvts.getRawParameterValue (pre + ".on");
    addAndMakeVisible (chip);
    addAndMakeVisible (power);
    setTooltip ("Click to edit Rhythm " + juce::String (r + 1) + ". Drag its number onto a knob to modulate it.");
    startTimerHz (30);
}

void RhythmOrb::resized()
{
    auto b = getLocalBounds();
    const int s = juce::jmin (b.getWidth(), b.getHeight() - 18);
    auto c = b.withHeight (s).withSizeKeepingCentre (s, s);
    chip.setBounds (c.getCentreX() - 26, c.getY() + (int) (s * 0.18f), 52, 22);
    power.setBounds (b.getX() + 2, b.getY() + 2, 22, 22);
}

void RhythmOrb::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float s = juce::jmin (b.getWidth(), b.getHeight() - 18.0f);
    auto c = b.withHeight (s).withSizeKeepingCentre (s, s).reduced (6.0f);
    const bool on = onRaw->load() >= 0.5f, sel = selected() == r;
    const auto col = r < 2 ? theme::pulsar : theme::pulsar.withRotatedHue (0.08f);
    {   // 3D orb: shadow, lit sphere, specular highlight
        juce::Path orb; orb.addEllipse (c);
        theme::softShadow (g, c, c.getWidth() * 0.5f, 0.8f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a3270), c.getCentreX() - c.getWidth() * 0.2f, c.getY(), juce::Colour (0xff05071a), c.getCentreX(), c.getBottom(), true));
        g.fillPath (orb);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f), c.getCentreX(), c.getY(), juce::Colours::white.withAlpha (0.0f), c.getCentreX(), c.getCentreY(), false));
        g.fillEllipse (c.getX() + c.getWidth() * 0.2f, c.getY() + 3.0f, c.getWidth() * 0.6f, c.getHeight() * 0.38f);
    }
    const float v = std::abs (proc.engine.rhythmValue[r].load());
    juce::Path ring; ring.addCentredArc (c.getCentreX(), c.getCentreY(), c.getWidth() * 0.5f, c.getWidth() * 0.5f, 0, 0, juce::MathConstants<float>::twoPi * (on ? v : 0.0f), true);
    g.setColour (juce::Colour (0xff1c2246)); g.drawEllipse (c, 3.0f);
    if (on && v > 0.001f) theme::glowStroke (g, ring, col, 3.0f);
    if (sel) { g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawEllipse (c.expanded (3.0f), 1.2f); }
    // type icon
    const int type = (int) typeRaw->load();
    auto icon = c.withSizeKeepingCentre (c.getWidth() * 0.5f, c.getHeight() * 0.16f).translated (0, -c.getHeight() * 0.02f);
    juce::Path p;
    if (type == Rhythm::LFO) { for (int i = 0; i <= 30; ++i) { const float x = icon.getX() + icon.getWidth() * i / 30.0f, y = icon.getCentreY() - std::sin (i / 30.0f * juce::MathConstants<float>::twoPi) * icon.getHeight() * 0.5f; if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); } }
    else if (type == Rhythm::Step) { const float hs[] { 0.3f, 0.9f, 0.5f, 0.7f }; for (int i = 0; i < 4; ++i) p.addRectangle (icon.getX() + i * icon.getWidth() / 4.0f + 1, icon.getBottom() - icon.getHeight() * hs[i], icon.getWidth() / 4.0f - 2, icon.getHeight() * hs[i]); }
    else { for (int i = 0; i < 6; ++i) p.addRectangle (icon.getX() + i * icon.getWidth() / 6.0f + 1, icon.getCentreY() - icon.getHeight() * (i % 2 ? 0.2f : 0.5f), 2, icon.getHeight() * (i % 2 ? 0.4f : 1.0f)); }
    g.setColour (col.withAlpha (on ? 1.0f : 0.4f));
    if (type == Rhythm::LFO) g.strokePath (p, juce::PathStrokeType (1.6f)); else g.fillPath (p);
    static const char* names[] { "LFO", "Steps", "Sidechain" };
    g.setColour (theme::text); g.setFont (theme::font (12.0f, true));
    g.drawText (names[juce::jlimit (0, 2, type)], c.withTrimmedTop (c.getHeight() * 0.58f).withHeight (16.0f), juce::Justification::centred);
    g.setColour (theme::dim); g.setFont (theme::font (11.0f));
    const auto& divs = divisions();
    g.drawText (type == Rhythm::Sidechain ? juce::String ("input") : juce::String (divs[(size_t) juce::jlimit (0, (int) divs.size() - 1, (int) rateRaw->load())].name),
                c.withTrimmedTop (c.getHeight() * 0.72f).withHeight (14.0f), juce::Justification::centred);
    g.setColour (sel ? col : theme::dim); g.setFont (theme::font (12.0f, true));
    g.drawText ("RHYTHM " + juce::String (r + 1), b.removeFromBottom (16.0f), juce::Justification::centred);
}

void RhythmOrb::mouseUp (const juce::MouseEvent&) { onSelect (r); }

//==============================================================================
FxSlotRow::FxSlotRow (ScatteredAudioProcessor& p, const juce::String& prefix, int section, juce::Colour c, int slotId,
                      std::function<void (int)> sel, std::function<int()> isSel)
    : proc (p), colour (c), id (slotId), onSelect (std::move (sel)), selected (std::move (isSel)),
      type (p, prefix, section, c), power (p, prefix + ".on", c)
{
    addAndMakeVisible (type);
    addAndMakeVisible (power);
    setTooltip ("Click to edit this slot's controls below");
    startTimerHz (8);
}

void FxSlotRow::resized()
{
    auto b = getLocalBounds().reduced (4, 3);
    power.setBounds (b.removeFromRight (b.getHeight()));
    b.removeFromRight (4);
    b.removeFromLeft (14);
    type.setBounds (b.removeFromLeft (juce::jmin (150, b.getWidth())));
}

void FxSlotRow::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool sel = selected() == id;
    juce::Path rp; rp.addRoundedRectangle (b, 6.0f);
    theme::softShadow (g, b, 6.0f, 0.6f);
    g.setGradientFill (juce::ColourGradient (sel ? juce::Colour (0xff2c3578) : juce::Colour (0xff1e2552), 0, b.getY(), sel ? juce::Colour (0xff121845) : juce::Colour (0xff0c1029), 0, b.getBottom(), false));
    g.fillPath (rp);
    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (b.withHeight (b.getHeight() * 0.45f).reduced (1.0f), 5.0f);
    if (sel) { g.setColour (colour.withAlpha (0.25f)); g.drawRoundedRectangle (b.expanded (1.5f), 7.5f, 2.5f); }
    g.setColour (sel ? colour : juce::Colour (0xff2a3366)); g.drawRoundedRectangle (b, 6.0f, sel ? 1.5f : 1.0f);
    g.setColour (colour.withAlpha (0.7f));
    for (int i = 0; i < 3; ++i) g.fillRect (b.getX() + 5.0f, b.getCentreY() - 4.0f + i * 3.5f, 6.0f, 1.2f);   // drag-grip look
}

void FxSlotRow::mouseUp (const juce::MouseEvent&) { onSelect (id); }

//==============================================================================
void VMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto label = r.removeFromBottom (28.0f);
    auto bar = r.withSizeKeepingCentre (6.0f, r.getHeight());
    theme::paintScreen (g, bar, 3.0f);
    const float db = sc::gainToDb (shown);
    const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
    g.setColour (db > 0 ? theme::danger : theme::text.withAlpha (0.85f));
    g.fillRoundedRectangle (bar.withTrimmedTop (bar.getHeight() * (1.0f - f)), 3.0f);
    g.setColour (theme::dim); g.setFont (theme::font (10.5f, true));
    g.drawText (name, label.removeFromTop (14.0f), juce::Justification::centred);
    g.setColour (theme::text);
    g.drawText (db < -59 ? juce::String ("-inf") : juce::String (db, 1), label, juce::Justification::centred);
}
