#include "Widgets.h"

using namespace sc;

//==============================================================================
juce::Colour modSourceColour (int section, int source)
{
    if (section == SecGlobal)
    {
        static const juce::uint32 c[] { 0xffb8f2e6, 0xffff9f6b, 0xffffffff, 0xffd0b8ff };
        return juce::Colour (c[juce::jlimit (0, 3, source)]);
    }
    if (section == SecPulsar)
    {
        static const juce::uint32 c[] { 0xff3de0ff, 0xff7dffb0, 0xffffd166, 0xffff6ad5, 0xffffffff, 0xffb0c4ff };
        return juce::Colour (c[juce::jlimit (0, 5, source)]);
    }
    static const juce::uint32 c[] { 0xff7dffb0, 0xffffd166, 0xffff6ad5, 0xff6ab8ff };
    return juce::Colour (c[juce::jlimit (0, 3, source)]);
}

void showModMenu (ScatteredAudioProcessor& proc, int paramIndex, juce::Component* target)
{
    const auto& d = ParamTable::get()[paramIndex];
    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String (d.name));
    if (d.section == SecGlobal || d.id.find (".env") != std::string::npos || d.id == "n.macro1" || d.id == "n.macro2"
        || d.id == "c.macro1" || d.id == "c.macro2" || d.id == "p.xyX" || d.id == "p.xyY")
    {
        menu.addItem (-1, "This control can't be modulated", false);
    }
    else
    {
        const int own = (int) d.section;
        const bool classic = proc.apvts.getRawParameterValue ("g.classic")->load() >= 0.5f;
        const auto& mods = proc.getMods();
        auto addSources = [&] (juce::PopupMenu& into, int section)
        {
            for (int s = 0; s < modSourceCount (section); ++s)
            {
                if (section == SecPulsar && classic && own == SecPulsar && ! pulsarSourceCanReach (s, d.id)) continue;
                const int existing = mods.find (section, s, paramIndex);
                const juce::String name (modSourceName (section, s));
                const int code = section * 10 + s;
                if (existing < 0) { into.addItem (1000 + code, "Modulate with " + name); continue; }
                const auto& e = mods.e[(size_t) existing];
                juce::PopupMenu sub;
                for (int k = 0; k < 9; ++k)
                {
                    const float dep = -1.0f + k * 0.25f;
                    if (std::abs (dep) < 0.01f) continue;
                    sub.addItem (20000 + code * 100 + k, (dep > 0 ? "+" : "") + juce::String (juce::roundToInt (dep * 100)) + "%", true, std::abs (e.depth - dep) < 0.01f);
                }
                sub.addSeparator();
                sub.addItem (3000 + code, "Bipolar (centred on the knob)", true, e.bipolar);
                sub.addItem (4000 + code, "Remove " + name);
                into.addSubMenu (name + "  (" + (e.depth > 0 ? "+" : "") + juce::String (juce::roundToInt (e.depth * 100)) + "%)", sub);
            }
        };
        addSources (menu, own);
        juce::PopupMenu global; addSources (global, SecGlobal);
        menu.addSubMenu ("Global sources", global);
        if (! classic)
            for (int sec : { 1, 2, 3 })
                if (sec != own)
                {
                    juce::PopupMenu other; addSources (other, sec);
                    static const char* names[] { "", "Nebula sources", "Corona sources", "Pulsar sources" };
                    menu.addSubMenu (names[sec], other);
                }
    }
    juce::Component::SafePointer<juce::Component> safe (target);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [&proc, paramIndex, safe] (int r)
    {
        if (r <= 0) return;
        auto m = proc.getMods();
        auto decode = [] (int code, int& sec, int& src) { sec = code / 10; src = code % 10; };
        int sec = 0, src = 0;
        if (r >= 20000)      { const int code = (r - 20000) / 100, k = (r - 20000) % 100; decode (code, sec, src);
                               const int i = m.find (sec, src, paramIndex); if (i >= 0) m.e[(size_t) i].depth = -1.0f + k * 0.25f; }
        else if (r >= 4000)  { decode (r - 4000, sec, src); m.remove (m.find (sec, src, paramIndex)); }
        else if (r >= 3000)  { decode (r - 3000, sec, src); const int i = m.find (sec, src, paramIndex); if (i >= 0) m.e[(size_t) i].bipolar = ! m.e[(size_t) i].bipolar; }
        else if (r >= 1000)  { decode (r - 1000, sec, src); ModEntry e; e.section = sec; e.source = src; e.target = paramIndex; e.depth = 0.5f; m.add (e); }
        proc.setMods (m);
        if (safe != nullptr) safe->repaint();
    });
}

//==============================================================================
ParamKnob::ParamKnob (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour accent)
    : proc (p), colour (accent)
{
    param = proc.apvts.getParameter (paramId);
    jassert (param != nullptr);
    index = pidx (paramId.toStdString());
    const auto& d = ParamTable::get()[index];

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setDoubleClickReturnValue (true, d.def);
    slider.setPopupMenuEnabled (false);
    slider.getProperties().set ("bipolar", d.min < 0.0f && d.max > 0.0f);
    slider.onRightClick = [this] { showModMenu (proc, index, this); };
    slider.onValueChange = [this]
    {
        refreshText();
        if (slider.isMouseButtonDown()) proc.postReadout (nameLabel.getText(), valueLabel.getText());
    };
    slider.onDragStart = [this] { proc.postReadout (nameLabel.getText(), valueLabel.getText()); };
    slider.setPopupDisplayEnabled (true, false, nullptr);
    slider.setTooltip (juce::String (d.name) + "\nRight-click: modulate. Double-click: reset.");
    addAndMakeVisible (slider);
    attachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, paramId, slider);
    slider.textFromValueFunction = [this] (double v) { return textFor (v); };
    dots = std::make_unique<ModDots> (proc, index);
    addAndMakeVisible (*dots);

    for (auto* l : { &nameLabel, &valueLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*l);
    }
    nameLabel.setFont (theme::font (12.5f, true));
    nameLabel.setColour (juce::Label::textColourId, theme::text);
    nameLabel.setText (juce::String (d.label), juce::dontSendNotification);
    valueLabel.setFont (theme::font (11.5f));
    valueLabel.setColour (juce::Label::textColourId, theme::dim);
    refreshText();
    startTimerHz (8);
}

ParamKnob::~ParamKnob() { stopTimer(); }

void ParamKnob::setFxSlot (const juce::String& typeParamId, int section, int k)
{
    fxTypeRaw = proc.apvts.getRawParameterValue (typeParamId);
    fxSection = section; fxK = k; lastFxType = -1;
    poll();
}

void ParamKnob::timerCallback()
{
    if (isShowing()) poll();   // hidden page: no work, no repaints
}

void ParamKnob::poll()
{
    if (fxTypeRaw != nullptr)
    {
        const auto& list = sectionFxList ((Section) fxSection);
        const int type = list[(size_t) juce::jlimit (0, (int) list.size() - 1, (int) fxTypeRaw->load())];
        if (type != lastFxType)
        {
            lastFxType = type;
            const auto& spec = fxSpecs (type)[(size_t) fxK];
            nameLabel.setText (spec.used ? spec.name : "-", juce::dontSendNotification);
            slider.setEnabled (spec.used && type != FxNone);
            slider.getProperties().set ("bipolar", spec.used && spec.kind == Kind::Float && spec.min < 0 && spec.max > 0);
            if (spec.used) slider.setDoubleClickReturnValue (true, spec.toNorm (spec.def));
            refreshText();
            repaint();
        }
    }
    if (proc.modsVersion() != lastModVersion)
    {
        // only repaint when an assignment that touches THIS knob changed (was: every knob on every mod edit)
        lastModVersion = proc.modsVersion();
        const auto& m = proc.getMods();
        juce::int64 sig = 0;
        for (int k = 0; k < m.n; ++k)
        {
            const auto& x = m.e[(size_t) k];
            if (x.target != index) continue;
            sig = sig * 31 + (juce::int64) (x.section * 64 + x.source) * 1000003
                + (juce::int64) juce::roundToInt (x.depth * 10000.0f) * 7 + (juce::int64) juce::roundToInt (x.offset * 10000.0f) * 13 + (x.bipolar ? 1 : 0) + k;
        }
        if (sig != lastModSig) { lastModSig = sig; repaint(); dots->repaint(); }
    }
}

juce::String ParamKnob::textFor (double sliderValue) const
{
    if (fxTypeRaw != nullptr && lastFxType >= 0)
    {
        const auto& spec = fxSpecs (lastFxType)[(size_t) fxK];
        if (! spec.used || lastFxType == FxNone) return {};
        const float v = spec.fromNorm ((float) sliderValue);
        if (spec.kind == Kind::Choice) return juce::String (spec.choices[(size_t) juce::jlimit (0, (int) spec.choices.size() - 1, (int) v)]);
        if (spec.kind == Kind::Bool)   return v >= 0.5f ? "On" : "Off";
        const juce::String u (spec.unit);
        if (u == "Hz") return v >= 1000 ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, v < 10 ? 2 : 0) + " Hz";
        if (u.isEmpty() && spec.min == 0 && spec.max == 1) return juce::String (juce::roundToInt (v * 100)) + "%";
        return juce::String (v, std::abs (v) < 10 ? 2 : 0) + (u.isNotEmpty() ? " " + u : juce::String());
    }
    return ScatteredAudioProcessor::formatValue (ParamTable::get()[index], (float) sliderValue);
}

void ParamKnob::refreshText()
{
    valueLabel.setText (textFor (slider.getValue()), juce::dontSendNotification);
}

bool ParamKnob::modulatable() const
{
    const auto& d = ParamTable::get()[index];
    return ! (d.section == SecGlobal || d.id.find (".env") != std::string::npos || d.id.find ("macro") != std::string::npos
              || d.id == "p.xyX" || d.id == "p.xyY");
}

bool ParamKnob::isInterestedInDragSource (const SourceDetails& d)
{
    const auto desc = d.description.toString();
    if (! desc.startsWith ("mod:") || ! modulatable()) return false;
    auto parts = juce::StringArray::fromTokens (desc, ":", "");
    const int section = parts[1].getIntValue(), source = parts[2].getIntValue();
    if (section == SecGlobal) return true;                                    // global sources reach everything
    const bool classic = proc.apvts.getRawParameterValue ("g.classic")->load() >= 0.5f;
    if (! classic) return true;                                               // unified routing: any source, any section
    const auto& pd = ParamTable::get()[index];
    if ((int) pd.section != section) return false;
    if (section == SecPulsar && ! pulsarSourceCanReach (source, pd.id)) return false;
    return true;
}

void ParamKnob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    auto parts = juce::StringArray::fromTokens (d.description.toString(), ":", "");
    ModEntry e; e.section = parts[1].getIntValue(); e.source = parts[2].getIntValue(); e.target = index; e.depth = 0.5f;
    auto m = proc.getMods();
    if (m.find (e.section, e.source, e.target) < 0) m.add (e);
    proc.setMods (m);
    repaint();
}

void ParamKnob::resized()
{
    auto r = getLocalBounds();
    valueLabel.setBounds (r.removeFromBottom (14));
    nameLabel.setBounds (r.removeFromBottom (15));
    slider.setBounds (r);
    dots->setBounds (getLocalBounds().withHeight (r.getHeight()));
    dots->toFront (false);
}

void ParamKnob::paintOverChildren (juce::Graphics& g)
{
    if (dropHover)
    {
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 6.0f, 1.5f);
    }
    const auto& mods = proc.getMods();
    auto sb = slider.getBounds().toFloat().reduced (4.0f);
    const float size = juce::jmin (sb.getWidth(), sb.getHeight());
    const auto c = sb.getCentre();
    const auto rp = slider.getRotaryParameters();
    float ring = size * 0.5f + 2.5f;
    const float base = (float) slider.valueToProportionOfLength (slider.getValue());
    for (int k = 0; k < mods.n; ++k)
    {
        const auto& m = mods.e[(size_t) k];
        if (m.target != index) continue;
        const float zero = base + m.offset;
        const float a = m.bipolar ? zero - std::abs (m.depth) : (m.depth > 0 ? zero : zero + m.depth);
        const float b = m.bipolar ? zero + std::abs (m.depth) : (m.depth > 0 ? zero + m.depth : zero);
        const float p0 = juce::jlimit (0.0f, 1.0f, a), p1 = juce::jlimit (0.0f, 1.0f, b);
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, ring, ring, 0, rp.startAngleRadians + p0 * (rp.endAngleRadians - rp.startAngleRadians),
                           rp.startAngleRadians + p1 * (rp.endAngleRadians - rp.startAngleRadians), true);
        g.setColour (modSourceColour (m.section, m.source));
        g.strokePath (arc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        ring += 3.0f;
    }
}

//==============================================================================
ParamToggle::ParamToggle (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour accent, const juce::String& text)
{
    const auto& d = ParamTable::get()[pidx (paramId.toStdString())];
    setButtonText (text.isNotEmpty() ? text : juce::String (d.label));
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setTooltip (juce::String (d.name));
    attachment = std::make_unique<APVTS::ButtonAttachment> (p.apvts, paramId, *this);
}

ParamCombo::ParamCombo (ScatteredAudioProcessor& p, const juce::String& paramId)
{
    const auto& d = ParamTable::get()[pidx (paramId.toStdString())];
    int id = 1;
    for (auto& c : d.choices) addItem (juce::String (c), id++);
    setTooltip (juce::String (d.name));
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (p.apvts, paramId, *this);
}

//==============================================================================
FxTypeButton::FxTypeButton (ScatteredAudioProcessor& p, const juce::String& slotPrefix, int sec, juce::Colour accent)
    : proc (p), prefix (slotPrefix), section (sec)
{
    raw = proc.apvts.getRawParameterValue (prefix + ".type");
    setColour (juce::TextButton::buttonOnColourId, accent);
    setTooltip ("Choose the effect in this slot");
    onClick = [this] { choose(); };
    timerCallback();
    startTimerHz (8);
}

void FxTypeButton::timerCallback()
{
    const auto& list = sectionFxList ((Section) section);
    const int menu = juce::jlimit (0, (int) list.size() - 1, (int) raw->load());
    const juce::String t = juce::String (fxTypeName (list[(size_t) menu])) + "  v";
    if (getButtonText() != t) setButtonText (t);
}

void FxTypeButton::choose()
{
    const auto& list = sectionFxList ((Section) section);
    juce::PopupMenu m;
    for (int i = 0; i < (int) list.size(); ++i) m.addItem (i + 1, fxTypeName (list[(size_t) i]), true, (int) raw->load() == i);
    juce::Component::SafePointer<FxTypeButton> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& pr = safe->proc;
        const int menu = r - 1;
        if (auto* tp = pr.apvts.getParameter (safe->prefix + ".type"))
        {
            tp->beginChangeGesture(); tp->setValueNotifyingHost (tp->convertTo0to1 ((float) menu)); tp->endChangeGesture();
        }
        const auto& spec = fxSpecs (sectionFxList ((Section) safe->section)[(size_t) menu]);
        for (int k = 0; k < 6; ++k)
            if (auto* pp = pr.apvts.getParameter (safe->prefix + ".p" + juce::String (k + 1)))
            {
                pp->beginChangeGesture();
                pp->setValueNotifyingHost (spec[(size_t) k].used ? spec[(size_t) k].toNorm (spec[(size_t) k].def) : 0.5f);
                pp->endChangeGesture();
            }
        safe->timerCallback();
    });
}

//==============================================================================
EnvEditor::EnvEditor (ScatteredAudioProcessor& p, int envIndex, juce::Colour accent) : proc (p), env (envIndex), colour (accent)
{
    shape = proc.getEnvShape (env);
    for (auto* b : { &shapesBtn, &randomBtn, &clearBtn }) { b->setColour (juce::TextButton::buttonOnColourId, accent); addAndMakeVisible (*b); }
    shapesBtn.onClick = [this]
    {
        // Built-in shapes, then your saved shapes (sub-presets), then save / open folder.
        juce::PopupMenu m;
        const auto& names = EnvShape::presetNames();
        for (int i = 0; i < (int) names.size(); ++i) m.addItem (i + 1, juce::String (names[(size_t) i]));
        const auto files = shapesFolder().findChildFiles (juce::File::findFiles, false, "*.scenv");
        juce::Array<juce::File> sorted (files); sorted.sort();
        if (! sorted.isEmpty())
        {
            m.addSeparator();
            m.addSectionHeader ("Your shapes");
            for (int i = 0; i < sorted.size(); ++i) m.addItem (500 + i, sorted[i].getFileNameWithoutExtension());
        }
        m.addSeparator();
        m.addItem (900, "Save this shape...");
        m.addItem (901, "Open shapes folder");
        juce::Component::SafePointer<EnvEditor> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&shapesBtn), [safe, sorted] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r < 500) { safe->shape = EnvShape::preset (r - 1); safe->commit(); safe->repaint(); }
            else if (r < 900) { safe->loadShapeFile (sorted[r - 500]); }
            else if (r == 900) safe->saveShapeDialog();
            else shapesFolder().startAsProcess();
        });
    };
    randomBtn.onClick = [this] { shape = EnvShape::random (rng, 4 + (int) (rng.uni() * 8)); commit(); repaint(); };
    clearBtn.onClick  = [this] { shape.clear(); shape.add (0, 0.5f); shape.add (1, 0.5f); commit(); repaint(); };
    setTooltip ("Click to add a point, drag to move, double-click to remove. Drag a line up or down to bend it.");
    startTimerHz (30);
}

juce::File EnvEditor::shapesFolder()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OCR Audio").getChildFile ("Scattered").getChildFile ("Shapes");
    d.createDirectory();
    return d;
}

void EnvEditor::loadShapeFile (const juce::File& f)
{
    EnvShape s;
    for (auto& tok : juce::StringArray::fromTokens (f.loadFileAsString().trim(), ";", ""))
    {
        auto parts = juce::StringArray::fromTokens (tok, ",", "");
        if (parts.size() >= 2) s.add (parts[0].getFloatValue(), parts[1].getFloatValue(), parts.size() > 2 ? parts[2].getFloatValue() : 0.0f);
    }
    if (s.n < 2) return;
    s.sort();
    shape = s; commit(); repaint();
}

void EnvEditor::saveShapeDialog()
{
    // Saves only the shape: the envelope's rate and humanize stay with the preset.
    auto* w = new juce::AlertWindow ("Save envelope shape", "Name this shape. It will appear under Shapes in every envelope.", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", "", "Shape name");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EnvEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isEmpty()) return;
        juce::StringArray pts;
        for (int k = 0; k < safe->shape.n; ++k)
            pts.add (juce::String (safe->shape.p[(size_t) k].x, 4) + "," + juce::String (safe->shape.p[(size_t) k].y, 4) + "," + juce::String (safe->shape.p[(size_t) k].curve, 3));
        shapesFolder().getChildFile (name + ".scenv").replaceWithText (pts.joinIntoString (";"));
    }), true);
}

void EnvEditor::resized()
{
    auto top = getLocalBounds().removeFromTop (22).reduced (2, 1);
    clearBtn.setBounds (top.removeFromRight (56));
    top.removeFromRight (4);
    randomBtn.setBounds (top.removeFromRight (66));
    top.removeFromRight (4);
    shapesBtn.setBounds (top.removeFromRight (70));
}

juce::Rectangle<float> EnvEditor::graph() const { return getLocalBounds().toFloat().withTrimmedTop (26.0f).reduced (6.0f, 4.0f); }

juce::Point<float> EnvEditor::toScreen (float x, float y) const
{
    auto g = graph();
    return { g.getX() + x * g.getWidth(), g.getBottom() - y * g.getHeight() };
}

int EnvEditor::hitNode (juce::Point<float> pt) const
{
    for (int i = 0; i < shape.n; ++i)
        if (toScreen (shape.p[(size_t) i].x, shape.p[(size_t) i].y).getDistanceFrom (pt) < 8.0f) return i;
    return -1;
}

void EnvEditor::paint (juce::Graphics& g)
{
    auto gr = graph();
    theme::paintScreen (g, gr.expanded (4.0f), 8.0f);
    g.setColour (theme::line);
    for (int i = 1; i < 8; ++i) g.drawVerticalLine ((int) (gr.getX() + gr.getWidth() * i / 8.0f), gr.getY(), gr.getBottom());
    g.drawHorizontalLine ((int) gr.getCentreY(), gr.getX(), gr.getRight());

    juce::Path path, fill;
    const int steps = juce::jmax (32, (int) gr.getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const float x = (float) i / steps;
        const auto pt = toScreen (x, shape.eval (juce::jmin (x, 0.99999f)));
        if (i == 0) { path.startNewSubPath (pt); fill.startNewSubPath (gr.getX(), gr.getBottom()); }
        path.lineTo (pt); fill.lineTo (pt);
    }
    fill.lineTo (gr.getRight(), gr.getBottom()); fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.35f), gr.getX(), gr.getY(), colour.withAlpha (0.0f), gr.getX(), gr.getBottom(), false));
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (path, juce::PathStrokeType (2.0f));
    for (int i = 0; i < shape.n; ++i)
    {
        const auto pt = toScreen (shape.p[(size_t) i].x, shape.p[(size_t) i].y);
        g.setColour (i == dragNode ? juce::Colours::white : colour.brighter (0.4f));
        g.fillEllipse (pt.x - 4.0f, pt.y - 4.0f, 8.0f, 8.0f);
    }
    const float ph = proc.engine.envPhase[env].load(), val = proc.engine.envValue[env].load();
    const auto head = toScreen (ph, val);
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawVerticalLine ((int) head.x, gr.getY(), gr.getBottom());
    g.setColour (juce::Colours::white);
    g.fillEllipse (head.x - 3.5f, head.y - 3.5f, 7.0f, 7.0f);

    g.setColour (colour);
    g.setFont (theme::font (13.0f, true));
    g.drawText ("ENV " + juce::String (env % 2 + 1), getLocalBounds().removeFromTop (22).reduced (6, 0), juce::Justification::centredLeft);
}

void EnvEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.position;
    if (! graph().expanded (6.0f).contains (pt)) return;
    dragNode = hitNode (pt);
    if (dragNode >= 0) return;
    auto gr = graph();
    const float x = juce::jlimit (0.0f, 1.0f, (pt.x - gr.getX()) / gr.getWidth());
    const float y = juce::jlimit (0.0f, 1.0f, (gr.getBottom() - pt.y) / gr.getHeight());
    const float onCurve = toScreen (x, shape.eval (juce::jmin (x, 0.99999f))).y;
    if (std::abs (onCurve - pt.y) < 8.0f && shape.n >= 2)
    {
        int seg = shape.n - 1;
        for (int i = 0; i < shape.n - 1; ++i) if (x >= shape.p[(size_t) i].x && x <= shape.p[(size_t) i + 1].x) { seg = i; break; }
        dragCurve = seg; curveStart = shape.p[(size_t) seg].curve; yStart = pt.y;
        return;
    }
    if (shape.n < EnvShape::kMax)
    {
        shape.add (x, y); shape.sort();
        for (int i = 0; i < shape.n; ++i) if (std::abs (shape.p[(size_t) i].x - x) < 1e-5f && std::abs (shape.p[(size_t) i].y - y) < 1e-5f) dragNode = i;
        commit(); repaint();
    }
}

void EnvEditor::mouseDrag (const juce::MouseEvent& e)
{
    auto gr = graph();
    if (dragNode >= 0)
    {
        auto& p = shape.p[(size_t) dragNode];
        float x = juce::jlimit (0.0f, 1.0f, (e.position.x - gr.getX()) / gr.getWidth());
        if (dragNode == 0) x = 0.0f;
        else if (dragNode == shape.n - 1) x = 1.0f;
        else x = juce::jlimit (shape.p[(size_t) dragNode - 1].x + 0.001f, shape.p[(size_t) dragNode + 1].x - 0.001f, x);
        p.x = x;
        p.y = juce::jlimit (0.0f, 1.0f, (gr.getBottom() - e.position.y) / gr.getHeight());
        commit(); repaint();
    }
    else if (dragCurve >= 0)
    {
        shape.p[(size_t) dragCurve].curve = juce::jlimit (-1.0f, 1.0f, curveStart + (e.position.y - yStart) / 80.0f);
        commit(); repaint();
    }
}

void EnvEditor::mouseUp (const juce::MouseEvent&) { dragNode = dragCurve = -1; }

void EnvEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = hitNode (e.position);
    if (i > 0 && i < shape.n - 1 && shape.n > 2)
    {
        for (int k = i; k < shape.n - 1; ++k) shape.p[(size_t) k] = shape.p[(size_t) k + 1];
        --shape.n;
        commit(); repaint();
    }
}

//==============================================================================
StepEditor::StepEditor (ScatteredAudioProcessor& p, int rhythmIndex) : proc (p), r (rhythmIndex)
{
    const juce::String pre = "p.r" + juce::String (r + 1);
    typeRaw = proc.apvts.getRawParameterValue (pre + ".type");
    stepsRaw = proc.apvts.getRawParameterValue (pre + ".steps");
    shapeRaw = proc.apvts.getRawParameterValue (pre + ".shape");
    pattern = proc.getPattern (r);
    for (auto* b : { &randomBtn, &clearBtn }) { b->setColour (juce::TextButton::buttonOnColourId, theme::pulsar); addAndMakeVisible (*b); }
    randomBtn.onClick = [this]
    {
        for (int i = 0; i < 32; ++i) pattern.v[(size_t) i] = i % 4 == 0 ? 0.7f + rng.uni() * 0.3f : (rng.uni() < 0.45f ? std::round (rng.uni() * 20.0f) / 20.0f : 0.0f);
        proc.setPattern (r, pattern); repaint();
    };
    clearBtn.onClick = [this] { pattern.v.fill (0.0f); proc.setPattern (r, pattern); repaint(); };
    startTimerHz (30);
}

void StepEditor::resized()
{
    auto top = getLocalBounds().removeFromTop (22).reduced (2, 1);
    clearBtn.setBounds (top.removeFromRight (52));
    top.removeFromRight (4);
    randomBtn.setBounds (top.removeFromRight (64));
}

juce::Rectangle<float> StepEditor::graph() const { return getLocalBounds().toFloat().withTrimmedTop (26.0f).reduced (4.0f, 2.0f); }

void StepEditor::timerCallback()
{
    if (! isShowing()) return;   // hidden page: no work, no repaints
    const bool isStep = (int) typeRaw->load() == Rhythm::Step;
    randomBtn.setVisible (isStep); clearBtn.setVisible (isStep);
    if (! isMouseButtonDown()) pattern = proc.getPattern (r);
    repaint();
}

void StepEditor::paint (juce::Graphics& g)
{
    auto gr = graph();
    theme::paintScreen (g, gr.expanded (3.0f), 7.0f);
    const int type = (int) typeRaw->load();
    g.setColour (theme::pulsar);
    g.setFont (theme::font (13.0f, true));
    static const char* names[] { "LFO", "STEPS", "SIDECHAIN" };
    g.drawText ("RHYTHM " + juce::String (r + 1) + "  " + names[juce::jlimit (0, 2, type)], getLocalBounds().removeFromTop (22).reduced (4, 0), juce::Justification::centredLeft);

    if (type == Rhythm::Step)
    {
        const int count = juce::jlimit (1, 32, (int) stepsRaw->load());
        const int cur = proc.engine.stepIndex[r].load();
        const float w = gr.getWidth() / 32.0f;
        for (int i = 0; i < 32; ++i)
        {
            auto cell = juce::Rectangle<float> (gr.getX() + i * w, gr.getY(), w, gr.getHeight()).reduced (1.0f, 0.0f);
            g.setColour (juce::Colour (i % 4 == 0 ? 0x223de0ff : 0x113de0ff)); g.fillRect (cell);
            const float v = pattern.v[(size_t) i];
            auto bar = cell.withTrimmedTop (cell.getHeight() * (1.0f - v));
            g.setColour (i < count ? (i == cur ? juce::Colours::white : theme::pulsar) : theme::pulsar.withAlpha (0.15f));
            g.fillRect (bar);
        }
    }
    else if (type == Rhythm::LFO)
    {
        Rhythm preview; preview.lfoShape = (int) shapeRaw->load(); preview.held = 0.6f; preview.prevHeld = -0.5f;
        juce::Path p;
        for (int i = 0; i <= 200; ++i)
        {
            const float x = i / 200.0f;
            float y = preview.lfoValue (std::fmod (x * 2.0f, 1.0f));
            if (preview.lfoShape == 7 || preview.lfoShape == 8) y = x < 0.5f ? (preview.lfoShape == 7 ? 0.6f : preview.lfoValue (x * 2.0f)) : -0.3f;
            const juce::Point<float> pt (gr.getX() + x * gr.getWidth(), gr.getCentreY() - y * gr.getHeight() * 0.45f);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (theme::pulsar); g.strokePath (p, juce::PathStrokeType (2.0f));
    }
    else
    {
        const float v = std::abs (proc.engine.rhythmValue[r].load());
        g.setColour (theme::pulsar.withAlpha (0.8f));
        g.fillRect (gr.withWidth (gr.getWidth() * juce::jlimit (0.0f, 1.0f, v)).reduced (0.0f, gr.getHeight() * 0.3f));
        g.setColour (theme::dim); g.setFont (theme::font (12.0f));
        g.drawText ("Route a track into Scattered's sidechain input", gr.toNearestInt(), juce::Justification::centredBottom);
    }
    // live output of this rhythm
    const float out = proc.engine.rhythmValue[r].load();
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.fillRect (gr.getRight() - 3.0f, gr.getCentreY() - out * gr.getHeight() * 0.5f, 3.0f, 2.0f);
}

void StepEditor::draw (const juce::MouseEvent& e)
{
    if ((int) typeRaw->load() != Rhythm::Step) return;
    auto gr = graph();
    if (! gr.expanded (4.0f).contains (e.position)) return;
    const int i = juce::jlimit (0, 31, (int) ((e.position.x - gr.getX()) / gr.getWidth() * 32.0f));
    pattern.v[(size_t) i] = std::round (juce::jlimit (0.0f, 1.0f, (gr.getBottom() - e.position.y) / gr.getHeight()) * 20.0f) / 20.0f;
    proc.setPattern (r, pattern);
    repaint();
}

//==============================================================================
XYPad::XYPad (ScatteredAudioProcessor& p, const juce::String& xParam, const juce::String& yParam, bool circular, juce::Colour accent,
              juce::String xName, juce::String yName)
    : px (p.apvts.getParameter (xParam)), py (p.apvts.getParameter (yParam)), circle (circular), colour (accent),
      xLabel (std::move (xName)), yLabel (std::move (yName))
{
    setTooltip ("Drag to move " + xLabel + " and " + yLabel + " together");
    startTimerHz (30);
}

void XYPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (6.0f);
    const float s = juce::jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (s, s);
    theme::paintScreen (g, r, 10.0f, circle);
    g.setColour (theme::line);
    for (float f : { 0.33f, 0.66f, 1.0f })
    {
        auto rr = r.withSizeKeepingCentre (s * f, s * f);
        if (circle) g.drawEllipse (rr, 1.0f); else g.drawRoundedRectangle (rr, 6.0f, 1.0f);
    }
    const float x = px->getValue(), y = py->getValue();
    const juce::Point<float> pt (r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight());
    juce::ColourGradient glow (colour.withAlpha (0.6f), pt.x, pt.y, colour.withAlpha (0.0f), pt.x + 30.0f, pt.y, true);
    g.setGradientFill (glow); g.fillEllipse (pt.x - 30, pt.y - 30, 60, 60);
    juce::Path ball; ball.addEllipse (pt.x - 9, pt.y - 9, 18, 18);
    theme::softShadow (g, { pt.x - 9, pt.y - 9, 18, 18 }, 9.0f, 0.8f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, pt.x - 3, pt.y - 6, colour.darker (0.6f), pt.x + 6, pt.y + 9, true));
    g.fillPath (ball);
    g.setColour (colour.brighter (0.4f)); g.drawEllipse (pt.x - 12, pt.y - 12, 24, 24, 1.5f);
    g.setColour (theme::dim); g.setFont (theme::font (12.0f, true));
    g.drawText (xLabel + " " + juce::String (juce::roundToInt (x * 100)) + "%", r.toNearestInt().removeFromBottom (16), juce::Justification::centred);
    g.drawText (yLabel + " " + juce::String (juce::roundToInt (y * 100)) + "%", r.toNearestInt().removeFromTop (16), juce::Justification::centred);
}

void XYPad::setFrom (juce::Point<float> p)
{
    auto r = getLocalBounds().toFloat().reduced (6.0f);
    const float s = juce::jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (s, s);
    float x = (p.x - r.getX()) / r.getWidth(), y = (r.getBottom() - p.y) / r.getHeight();
    if (circle)
    {
        const float dx = x - 0.5f, dy = y - 0.5f, d = std::sqrt (dx * dx + dy * dy);
        if (d > 0.5f) { x = 0.5f + dx / d * 0.5f; y = 0.5f + dy / d * 0.5f; }
    }
    px->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, x));
    py->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, y));
    repaint();
}

void XYPad::mouseDown (const juce::MouseEvent& e) { px->beginChangeGesture(); py->beginChangeGesture(); setFrom (e.position); }
void XYPad::mouseDrag (const juce::MouseEvent& e) { setFrom (e.position); }
void XYPad::mouseUp (const juce::MouseEvent&)     { px->endChangeGesture(); py->endChangeGesture(); }

//==============================================================================
GravityWell::GravityWell (ScatteredAudioProcessor& p) : proc (p), px (p.apvts.getParameter ("g.gx")), py (p.apvts.getParameter ("g.gy"))
{
    setTooltip ("Gravity Well: drag the planet. The closer it orbits a star, the harder that section pulls. Turn on GRAVITY to use it.");
    startTimerHz (30);
}

void GravityWell::timerCallback()
{
    if (! isShowing()) return;   // hidden page: no work, no repaints
    const float dt = 1.0f / 30.0f;
    auto r = getLocalBounds().toFloat();
    const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 40.0f;
    const auto c = r.getCentre();
    const juce::Point<float> planet (c.x + (px->getValue() * 2.0f - 1.0f) * R, c.y + (py->getValue() * 2.0f - 1.0f) * R);
    const int grains = proc.engine.grainCount.load();
    const float heat = proc.engine.gravityWeight[1].load();
    const int spawn = juce::jmin (12, grains / 3 + (rng.nextFloat() < 0.4f ? 1 : 0));
    for (int i = 0; i < spawn; ++i)
    {
        const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi, sp = 20.0f + rng.nextFloat() * 120.0f;
        parts.push_back ({ planet, { std::cos (a) * sp, std::sin (a) * sp }, 0.0f, 0.6f + rng.nextFloat() * 0.9f, rng.nextFloat() < heat * 0.6f });
    }
    for (auto& q : parts) { q.pos += q.vel * dt; q.life += dt; }
    parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const Particle& q) { return q.life >= q.maxLife; }), parts.end());
    if (parts.size() > 700) parts.erase (parts.begin(), parts.begin() + (long) (parts.size() - 700));
    const int f = proc.engine.shatterFlash.load();
    if (f != lastFlash) { lastFlash = f; flash = 1.0f; }
    flash *= 0.85f;
    repaint();
}

void GravityWell::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 40.0f;
    const auto c = r.getCentre();
    const bool on = proc.apvts.getRawParameterValue ("g.gravity")->load() >= 0.5f;

    juce::ColourGradient bg (juce::Colour (0x5a281e5a), c.x, c.y, juce::Colour (0x0005060f), c.x + R * 1.2f, c.y, true);
    g.setGradientFill (bg); g.fillEllipse (c.x - R * 1.2f, c.y - R * 1.2f, R * 2.4f, R * 2.4f);
    const float dashes[] { 3.0f, 6.0f };
    for (float f : { 0.33f, 0.66f, 1.0f })
    {
        juce::Path ring; ring.addEllipse (c.x - R * f, c.y - R * f, R * f * 2, R * f * 2);
        juce::Path dashed; juce::PathStrokeType (1.0f).createDashedStroke (dashed, ring, dashes, 2);
        g.setColour (theme::line); g.fillPath (dashed);
    }
    // output ring
    const float lvl = juce::jlimit (0.0f, 1.0f, proc.engine.outLevel.load());
    g.setColour (theme::pulsar.withAlpha (0.25f + 0.5f * lvl));
    g.drawEllipse (c.x - R * (0.25f + lvl * 0.1f), c.y - R * (0.25f + lvl * 0.1f), R * (0.5f + lvl * 0.2f), R * (0.5f + lvl * 0.2f), 1.5f);

    struct Star { float a; const char* name; juce::Colour col; int w; };
    const Star stars[] { { -juce::MathConstants<float>::halfPi, "Nebula", theme::nebula, 0 }, { juce::MathConstants<float>::pi / 6.0f, "Supernova", theme::corona, 1 },
                         { juce::MathConstants<float>::pi * 5.0f / 6.0f, "Pulsar", theme::pulsar, 2 } };
    for (auto& s : stars)
    {
        const float sx = c.x + std::cos (s.a) * R * 0.82f, sy = c.y + std::sin (s.a) * R * 0.82f;
        const float w = on ? proc.engine.gravityWeight[s.w].load() : 0.35f;
        const float rr = 8.0f + w * 16.0f;
        juce::ColourGradient glow (s.col, sx, sy, s.col.withAlpha (0.0f), sx + rr * 3.0f, sy, true);
        g.setGradientFill (glow); g.fillEllipse (sx - rr * 3, sy - rr * 3, rr * 6, rr * 6);
        g.setColour (juce::Colours::white); g.fillEllipse (sx - 3 - w * 3, sy - 3 - w * 3, 6 + w * 6, 6 + w * 6);
        if (s.w == 2)   // Pulsar: rings pulse with the rhythms
        {
            float pulse = 0; for (int k = 0; k < 4; ++k) pulse = juce::jmax (pulse, std::abs (proc.engine.rhythmValue[k].load()));
            g.setColour (s.col.withAlpha (0.25f + 0.5f * pulse));
            for (int k = 1; k <= 2; ++k) g.drawEllipse (sx - rr * (1.0f + k * pulse), sy - rr * (1.0f + k * pulse), rr * 2 * (1.0f + k * pulse), rr * 2 * (1.0f + k * pulse), 1.2f);
        }
        if (s.w == 1)   // Supernova: corona flares with how hard the stages are working
        {
            const float heat = juce::jmax (proc.engine.stageActivity[0].load(), juce::jmax (proc.engine.stageActivity[1].load(), proc.engine.stageActivity[2].load()));
            juce::Path flare;
            for (int k = 0; k < 12; ++k)
            {
                const float a = k * juce::MathConstants<float>::twoPi / 12.0f + (float) juce::Time::getMillisecondCounter() * 0.0004f;
                flare.startNewSubPath (sx + std::cos (a) * rr * 0.8f, sy + std::sin (a) * rr * 0.8f);
                flare.lineTo (sx + std::cos (a) * rr * (1.2f + heat * 1.6f), sy + std::sin (a) * rr * (1.2f + heat * 1.6f));
            }
            g.setColour (s.col.withAlpha (0.2f + heat * 0.6f)); g.strokePath (flare, juce::PathStrokeType (1.5f));
        }
        g.setColour (s.col); g.setFont (theme::font (15.0f, true));
        const float ly = s.a < 0 ? sy - rr - 26.0f : sy + rr + 6.0f;
        g.drawText (juce::String (s.name) + (on ? "  " + juce::String (juce::roundToInt (w * 100)) + "%" : juce::String()),
                    juce::Rectangle<float> (sx - 90, ly, 180, 20), juce::Justification::centred);
    }
    for (auto& q : parts)
    {
        const float a = 1.0f - q.life / q.maxLife;
        g.setColour ((q.hot ? theme::corona : theme::nebula).withAlpha (a));
        g.fillRect (q.pos.x - 1.2f, q.pos.y - 1.2f, 2.4f, 2.4f);
    }
    const juce::Point<float> planet (c.x + (px->getValue() * 2.0f - 1.0f) * R, c.y + (py->getValue() * 2.0f - 1.0f) * R);
    const float pr = 13.0f + flash * 8.0f;
    const float heatNow = juce::jmax (proc.engine.stageActivity[0].load(), juce::jmax (proc.engine.stageActivity[1].load(), proc.engine.stageActivity[2].load()));
    const auto haloCol = theme::pulsar.interpolatedWith (theme::corona, juce::jlimit (0.0f, 1.0f, heatNow * 1.5f));
    juce::ColourGradient halo (haloCol.withAlpha (0.5f), planet.x, planet.y, haloCol.withAlpha (0.0f), planet.x + pr * 2.6f, planet.y, true);
    g.setGradientFill (halo); g.fillEllipse (planet.x - pr * 2.6f, planet.y - pr * 2.6f, pr * 5.2f, pr * 5.2f);
    juce::ColourGradient body (juce::Colour (0xffeaffff), planet.x - pr * 0.35f, planet.y - pr * 0.35f, juce::Colour (0xff20206a), planet.x + pr, planet.y + pr, true);
    body.addColour (0.5, juce::Colour (0xff5fb8ff));
    g.setGradientFill (body); g.fillEllipse (planet.x - pr, planet.y - pr, pr * 2, pr * 2);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.6f : 0.25f));
    g.drawEllipse (planet.x - pr * 1.7f, planet.y - pr * 0.45f, pr * 3.4f, pr * 0.9f, 1.0f);
    if (! on)
    {
        g.setColour (theme::dim); g.setFont (theme::font (13.0f));
        g.drawText ("Gravity is off: every section runs at its own Dry/Wet", r.removeFromBottom (22), juce::Justification::centred);
    }
}

void GravityWell::moveTo (juce::Point<float> p)
{
    auto r = getLocalBounds().toFloat();
    const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 40.0f;
    const auto c = r.getCentre();
    float x = (p.x - c.x) / R, y = (p.y - c.y) / R;
    const float d = std::sqrt (x * x + y * y);
    if (d > 1.0f) { x /= d; y /= d; }
    px->setValueNotifyingHost ((x + 1.0f) * 0.5f);
    py->setValueNotifyingHost ((y + 1.0f) * 0.5f);
}
void GravityWell::mouseDown (const juce::MouseEvent& e) { px->beginChangeGesture(); py->beginChangeGesture(); moveTo (e.position); }
void GravityWell::mouseDrag (const juce::MouseEvent& e) { moveTo (e.position); }
void GravityWell::mouseUp (const juce::MouseEvent&)     { px->endChangeGesture(); py->endChangeGesture(); }

//==============================================================================
DistortionView::DistortionView (ScatteredAudioProcessor& p, int s) : proc (p), stage (s)
{
    const juce::String pre = "c.s" + juce::String (stage + 1);
    typeRaw = proc.apvts.getRawParameterValue (pre + ".type");
    shapeRaw = proc.apvts.getRawParameterValue (pre + ".shape");
    driveRaw = proc.apvts.getRawParameterValue (pre + ".drive");
    startTimerHz (20);
}

void DistortionView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    theme::paintScreen (g, r, 8.0f);
    const float act = proc.engine.stageActivity[stage].load();
    g.setColour (theme::corona.withAlpha (0.10f + act * 0.25f)); g.drawRoundedRectangle (r, 8.0f, 2.0f);
    g.setColour (theme::line);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    g.drawVerticalLine ((int) r.getCentreX(), r.getY(), r.getBottom());
    const int type = (int) typeRaw->load();
    const float shape = shapeRaw->load(), drive = sc::dbToGain (driveRaw->load() * 0.5f);
    juce::Path p;
    for (int i = 0; i <= 160; ++i)
    {
        const float u = -1.0f + 2.0f * i / 160.0f;
        const float y = juce::jlimit (-1.2f, 1.2f, Corona::curve (type, u * drive, shape));
        const juce::Point<float> pt (r.getX() + (u + 1.0f) * 0.5f * r.getWidth(), r.getCentreY() - y * r.getHeight() * 0.4f);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (theme::corona); g.strokePath (p, juce::PathStrokeType (2.0f));
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    theme::paintScreen (g, r, 3.0f);
    const float db = sc::gainToDb (shown);
    const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
    g.setColour (db > 0.0f ? theme::danger : colour);
    g.fillRoundedRectangle (r.withWidth (r.getWidth() * f), 3.0f);
}

//==============================================================================
ModMatrixView::ModMatrixView (ScatteredAudioProcessor& p) : proc (p)
{
    section.addItem ("Global", 1); section.addItem ("Nebula", 2); section.addItem ("Corona", 3); section.addItem ("Pulsar", 4);
    section.setSelectedId (2, juce::dontSendNotification);
    section.onChange = [this] { refillSources(); refillTargets(); };
    source.onChange = [this] { refillTargets(); };
    for (auto* c : { &section, &source, &target }) addAndMakeVisible (*c);
    addBtn.setColour (juce::TextButton::buttonOnColourId, theme::pulsar);
    addBtn.onClick = [this]
    {
        const int t = target.getSelectedId() - 1;
        if (t < 0 || t >= (int) targetIndices.size()) return;
        auto m = proc.getMods();
        ModEntry e; e.section = section.getSelectedId() - 1; e.source = source.getSelectedId() - 1; e.target = targetIndices[(size_t) t]; e.depth = 0.5f;
        if (m.find (e.section, e.source, e.target) < 0) m.add (e);
        proc.setMods (m);
    };
    clearAll.onClick = [this] { proc.setMods (ModMatrix()); };
    addAndMakeVisible (addBtn); addAndMakeVisible (clearAll);
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    refillSources(); refillTargets();
    startTimerHz (10);
}

void ModMatrixView::refillSources()
{
    const int sec = section.getSelectedId() - 1;
    source.clear (juce::dontSendNotification);
    for (int s = 0; s < modSourceCount (sec); ++s) source.addItem (modSourceName (sec, s), s + 1);
    source.setSelectedId (1, juce::dontSendNotification);
}

void ModMatrixView::refillTargets()
{
    const int sec = section.getSelectedId() - 1, src = source.getSelectedId() - 1;
    const bool classic = proc.apvts.getRawParameterValue ("g.classic")->load() >= 0.5f;
    target.clear (juce::dontSendNotification);
    targetIndices.clear();
    const auto& T = ParamTable::get();
    for (int i = 0; i < T.size(); ++i)
    {
        const auto& d = T[i];
        if (d.section == SecGlobal) continue;
        if (sec != SecGlobal && classic && (int) d.section != sec) continue;
        if (d.id.find (".env") != std::string::npos || d.id.find ("macro") != std::string::npos || d.id == "p.xyX" || d.id == "p.xyY") continue;
        if (sec == SecPulsar && classic && ! pulsarSourceCanReach (src, d.id)) continue;
        targetIndices.push_back (i);
        target.addItem (juce::String (d.name), (int) targetIndices.size());
    }
    target.setSelectedId (1, juce::dontSendNotification);
}

void ModMatrixView::timerCallback()
{
    if (! isShowing()) return;   // hidden page: no work, no repaints
    if (proc.modsVersion() != shownVersion) { shownVersion = proc.modsVersion(); rebuild(); }
}

void ModMatrixView::rebuild()
{
    rows.clear();
    list.removeAllChildren();
    const auto& m = proc.getMods();
    const auto& T = ParamTable::get();
    static const char* secNames[] { "Global", "Nebula", "Corona", "Pulsar" };
    for (int k = 0; k < m.n; ++k)
    {
        const auto e = m.e[(size_t) k];
        auto row = std::make_unique<Row>();
        row->text.setText (juce::String (secNames[juce::jlimit (0, 3, e.section)]) + "  " + modSourceName (e.section, e.source) + "  >  "
                           + (e.target >= 0 && e.target < T.size() ? juce::String (T[e.target].name) : juce::String ("?")), juce::dontSendNotification);
        row->text.setColour (juce::Label::textColourId, modSourceColour (e.section, e.source));
        row->text.setFont (theme::font (14.0f));
        row->depth.setSliderStyle (juce::Slider::LinearHorizontal);
        row->depth.setRange (-1.0, 1.0, 0.01);
        row->depth.setValue (e.depth, juce::dontSendNotification);
        row->depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        row->depth.setColour (juce::Slider::trackColourId, modSourceColour (e.section, e.source));
        row->depth.onDragEnd = [this, k, sl = &row->depth]
        {
            auto mm = proc.getMods();
            if (k < mm.n) { mm.e[(size_t) k].depth = (float) sl->getValue(); proc.setMods (mm); }
        };
        row->bipolar.setClickingTogglesState (true);
        row->bipolar.setToggleState (e.bipolar, juce::dontSendNotification);
        row->bipolar.setColour (juce::TextButton::buttonOnColourId, theme::pulsar);
        row->bipolar.onClick = [this, k, b = &row->bipolar]
        {
            auto mm = proc.getMods();
            if (k < mm.n) { mm.e[(size_t) k].bipolar = b->getToggleState(); proc.setMods (mm); }
        };
        row->del.onClick = [this, k] { auto mm = proc.getMods(); mm.remove (k); proc.setMods (mm); };
        for (juce::Component* c : { (juce::Component*) &row->text, (juce::Component*) &row->depth, (juce::Component*) &row->bipolar, (juce::Component*) &row->del })
            list.addAndMakeVisible (c);
        rows.push_back (std::move (row));
    }
    resized();
    repaint();
}

void ModMatrixView::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (34);
    auto bar = r.removeFromTop (30);
    section.setBounds (bar.removeFromLeft (120)); bar.removeFromLeft (8);
    source.setBounds (bar.removeFromLeft (130));  bar.removeFromLeft (8);
    clearAll.setBounds (bar.removeFromRight (100)); bar.removeFromRight (8);
    addBtn.setBounds (bar.removeFromRight (80));  bar.removeFromRight (8);
    target.setBounds (bar);
    r.removeFromTop (34);
    viewport.setBounds (r);
    const int w = juce::jmax (400, r.getWidth() - 14);
    list.setSize (w, juce::jmax (r.getHeight(), (int) rows.size() * 34));
    int y = 0;
    for (auto& row : rows)
    {
        juce::Rectangle<int> line (0, y, w, 30);
        row->del.setBounds (line.removeFromRight (30)); line.removeFromRight (8);
        row->bipolar.setBounds (line.removeFromRight (80)); line.removeFromRight (8);
        row->depth.setBounds (line.removeFromRight (260)); line.removeFromRight (8);
        row->text.setBounds (line);
        y += 34;
    }
}

void ModMatrixView::paint (juce::Graphics& g)
{
    theme::paintPanel (g, getLocalBounds().toFloat(), theme::text, "MODULATION");
    g.setColour (theme::dim); g.setFont (theme::font (13.0f));
    g.drawText ("Every assignment in one place. You can also right-click any knob. Pulsar rhythms 1-2 move engine A, rhythms 3-4 move engine B.",
                getLocalBounds().reduced (14).removeFromTop (34).withTrimmedTop (16), juce::Justification::centredLeft);
    if (rows.empty())
    {
        g.drawText ("No modulation yet. Pick a source and a target above, or right-click a knob.", getLocalBounds().reduced (14).withTrimmedTop (110).removeFromTop (30),
                    juce::Justification::centredLeft);
    }
}

//==============================================================================
ParamHSlider::ParamHSlider (ScatteredAudioProcessor& p, const juce::String& paramId, juce::Colour accent) : colour (accent)
{
    param = p.apvts.getParameter (paramId);
    const auto& d = ParamTable::get()[pidx (paramId.toStdString())];
    label = juce::String (d.label);
    slider.setSliderStyle (juce::Slider::LinearBar);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::trackColourId, accent.withAlpha (0.45f));
    slider.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff141938));
    slider.setDoubleClickReturnValue (true, d.def);
    slider.setTooltip (juce::String (d.name));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    attachment = std::make_unique<APVTS::SliderAttachment> (p.apvts, paramId, slider);
}

void ParamHSlider::paintOverChildren (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (8, 0);
    g.setFont (theme::font (12.0f, true));
    g.setColour (theme::text);
    g.drawText (label, r, juce::Justification::centredLeft);
    g.setFont (theme::font (12.0f));
    g.drawText (param != nullptr ? param->getCurrentValueAsText() : juce::String(), r, juce::Justification::centredRight);
    g.setColour (juce::Colour (0xff2a3366));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
}

void GrainScope::timerCallback()
{
    if (! isShowing()) return;   // hidden page: no work, no repaints
    history[(size_t) head] = juce::jlimit (0.0f, 1.0f, proc.engine.outLevel.load());
    head = (head + 1) % (int) history.size();
    const int grains = proc.engine.grainCount.load();
    const int spawn = juce::jmin (6, grains / 4 + (grains > 0 && rng.nextFloat() < 0.5f ? 1 : 0));
    for (int i = 0; i < spawn; ++i)
        dots.push_back ({ 0.92f + rng.nextFloat() * 0.06f, 0.5f + proc.engine.lastGrainPan.load() * 0.35f + (rng.nextFloat() - 0.5f) * 0.3f, 1.0f });
    for (auto& d : dots) { d.x -= 0.012f; d.life -= 0.02f; }
    dots.erase (std::remove_if (dots.begin(), dots.end(), [] (const Dot& d) { return d.life <= 0.0f || d.x < 0.0f; }), dots.end());
    repaint();
}

void GrainScope::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    theme::paintScreen (g, r, 6.0f);
    g.setColour (juce::Colour (0xff1c2246));
    for (int i = 1; i < 6; ++i) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * i / 6.0f), r.getY() + 4, r.getBottom() - 4);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 4, r.getRight() - 4);

    juce::Path band;
    const int n = (int) history.size();
    for (int i = 0; i < n; ++i)
    {
        const float v = history[(size_t) ((head + i) % n)];
        const float x = r.getX() + r.getWidth() * i / (float) (n - 1);
        if (i == 0) band.startNewSubPath (x, r.getCentreY() - v * r.getHeight() * 0.42f); else band.lineTo (x, r.getCentreY() - v * r.getHeight() * 0.42f);
    }
    for (int i = n - 1; i >= 0; --i)
    {
        const float v = history[(size_t) ((head + i) % n)];
        band.lineTo (r.getX() + r.getWidth() * i / (float) (n - 1), r.getCentreY() + v * r.getHeight() * 0.42f);
    }
    band.closeSubPath();
    g.setGradientFill (juce::ColourGradient (theme::nebula.withAlpha (0.45f), r.getCentreX(), r.getY(), theme::nebula.withAlpha (0.08f), r.getCentreX(), r.getCentreY(), true));
    g.fillPath (band);
    for (auto& d : dots)
    {
        g.setColour (juce::Colours::white.withAlpha (d.life * 0.9f));
        g.fillEllipse (r.getX() + d.x * r.getWidth() - 1.5f, r.getY() + d.y * r.getHeight() - 1.5f, 3.0f, 3.0f);
    }
    g.setColour (theme::dim); g.setFont (theme::font (11.0f, true));
    g.drawText (juce::String (proc.engine.grainCount.load()) + " GRAINS", r.reduced (8, 4).toNearestInt(), juce::Justification::topRight);
    g.setColour (juce::Colour (0xff222a55)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
}

//==============================================================================
ModSourceChip::ModSourceChip (int sec, int src, juce::String text) : section (sec), source (src), label (std::move (text))
{
    setTooltip ("Drag onto a knob to modulate it with " + label);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModSourceChip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto c = modSourceColour (section, source);
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.28f), 0, r.getY(), c.withAlpha (0.08f), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (c.withAlpha (0.25f)); g.drawRoundedRectangle (r.expanded (1.5f), r.getHeight() * 0.5f + 1.5f, 2.0f);
    g.setColour (c); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    auto dot = r.removeFromLeft (r.getHeight()).reduced (3.0f);
    g.setGradientFill (juce::ColourGradient (c.brighter (0.6f), dot.getCentreX(), dot.getY(), c.darker (0.4f), dot.getCentreX(), dot.getBottom(), false));
    g.fillEllipse (dot);
    g.setColour (theme::sky); g.setFont (theme::font (dot.getHeight() * 0.9f, true));
    g.drawText ("+", dot, juce::Justification::centred);
    g.setColour (theme::text); g.setFont (theme::font (11.5f, true));
    g.drawText (label, r.reduced (4.0f, 0.0f), juce::Justification::centredLeft);
}

void ModSourceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) return;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! c->isDragAndDropActive())
        {
            juce::Image img (juce::Image::ARGB, 18, 18, true);
            { juce::Graphics g (img); g.setColour (modSourceColour (section, source)); g.fillEllipse (1, 1, 16, 16); }
            c->startDragging (describe (section, source), this, juce::ScaledImage (img), true);
        }
}

//==============================================================================
std::vector<int> ParamKnob::ModDots::entries() const
{
    std::vector<int> v;
    const auto& m = proc.getMods();
    for (int k = 0; k < m.n; ++k) if (m.e[(size_t) k].target == index) v.push_back (k);
    return v;
}

int ParamKnob::ModDots::dotAt (juce::Point<int> p) const
{
    const auto list = entries();
    for (int i = 0; i < (int) list.size() && i < 5; ++i)
        if (dotCentre (i).getDistanceFrom (p) <= 6) return list[(size_t) i];
    return -1;
}

void ParamKnob::ModDots::paint (juce::Graphics& g)
{
    const auto list = entries();
    const auto& m = proc.getMods();
    for (int i = 0; i < (int) list.size() && i < 5; ++i)
    {
        const auto& e = m.e[(size_t) list[(size_t) i]];
        const auto c = dotCentre (i).toFloat();
        const auto col = modSourceColour (e.section, e.source);
        g.setColour (juce::Colour (0xff0b0e22)); g.fillEllipse (c.x - 5.5f, c.y - 5.5f, 11.0f, 11.0f);
        juce::Path arc;
        const float a0 = 0.0f, a1 = e.depth * juce::MathConstants<float>::twoPi;
        arc.addPieSegment (c.x - 4.5f, c.y - 4.5f, 9.0f, 9.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), 0.0f);
        g.setColour (col); g.fillPath (arc);
        g.drawEllipse (c.x - 4.5f, c.y - 4.5f, 9.0f, 9.0f, 1.0f);
        if (std::abs (e.offset) > 0.001f) { g.setColour (juce::Colours::white); g.fillEllipse (c.x - 1.2f, c.y - 1.2f, 2.4f, 2.4f); }
    }
}

void ParamKnob::ModDots::mouseDown (const juce::MouseEvent& e)
{
    dragEntry = dotAt (e.getPosition());
    if (dragEntry < 0) return;
    const auto en = proc.getMods().e[(size_t) dragEntry];
    startDepth = en.depth; startOffset = en.offset;
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (juce::String (modSourceName (en.section, en.source)) + "  >  " + juce::String (ParamTable::get()[index].name));
        menu.addItem (1, "Unipolar (from the knob)", true, ! en.bipolar);
        menu.addItem (2, "Bipolar (around the knob)", true, en.bipolar);
        menu.addItem (3, "Reset zero point", std::abs (en.offset) > 0.001f);
        menu.addItem (4, "Invert depth");
        menu.addSeparator();
        menu.addItem (5, "Remove");
        juce::Component::SafePointer<ModDots> safe (this);
        const int entry = dragEntry;
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, entry] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto m = safe->proc.getMods();
            if (entry >= m.n) return;
            auto& x = m.e[(size_t) entry];
            if (r == 1) x.bipolar = false; else if (r == 2) x.bipolar = true; else if (r == 3) x.offset = 0; else if (r == 4) x.depth = -x.depth;
            else if (r == 5) m.remove (entry);
            safe->proc.setMods (m);
        });
        dragEntry = -1;
    }
}

void ParamKnob::ModDots::mouseDrag (const juce::MouseEvent& e)
{
    if (dragEntry < 0) return;
    auto m = proc.getMods();
    if (dragEntry >= m.n) return;
    const float dy = (float) -e.getDistanceFromDragStartY() / 120.0f;
    auto& x = m.e[(size_t) dragEntry];
    if (e.mods.isShiftDown()) x.offset = juce::jlimit (-1.0f, 1.0f, startOffset + dy);
    else                      x.depth  = juce::jlimit (-1.0f, 1.0f, startDepth + dy);
    proc.setMods (m);
    const auto& T = ParamTable::get();
    proc.postReadout (juce::String (modSourceName (x.section, x.source)) + " > " + juce::String (T[index].label),
                      e.mods.isShiftDown() ? "zero " + juce::String (juce::roundToInt (x.offset * 100)) + "%"
                                           : "depth " + juce::String (juce::roundToInt (x.depth * 100)) + "%");
    repaint();
}

void ParamKnob::ModDots::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int k = dotAt (e.getPosition());
    if (k < 0) return;
    auto m = proc.getMods();
    m.e[(size_t) k].depth = 0.5f; m.e[(size_t) k].offset = 0.0f;
    proc.setMods (m);
}

//==============================================================================
void ReadoutPane::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    theme::paintScreen (g, r, 8.0f);
    g.setColour (juce::Colour (0xff222a55)); g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    auto t = r.reduced (12.0f, 8.0f);
    g.setColour (theme::dim); g.setFont (theme::font (12.0f, true));
    g.drawText (name.toUpperCase(), t.removeFromTop (16.0f), juce::Justification::centredLeft);
    g.setColour (theme::text); g.setFont (theme::font (24.0f, true));
    g.drawFittedText (value, t.toNearestInt(), juce::Justification::centredLeft, 1);
}

//==============================================================================
PresetBrowser::PresetBrowser (ScatteredAudioProcessor& p) : proc (p)
{
    search.setTextToShowWhenEmpty ("Search names and tags", theme::dim);
    search.onTextChange = [this] { refresh(); };
    addAndMakeVisible (search);
    for (auto& c : PresetManager::categories())
    {
        auto b = std::make_unique<juce::TextButton> (c);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (91);
        b->setColour (juce::TextButton::buttonOnColourId, theme::pulsar);
        b->onClick = [this, c] { category = c; refresh(); };
        if (c == "All") b->setToggleState (true, juce::dontSendNotification);
        addAndMakeVisible (*b);
        catButtons.push_back (std::move (b));
    }
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    saveBtn.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Name your preset.", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.presets.currentName, "Preset name");
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<PresetBrowser> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (safe != nullptr && r == 1 && safe->proc.presets.saveUser (w->getTextEditorContents ("name"))) safe->refresh();
        }), true);
    };
    deleteBtn.onClick = [this]
    {
        const int row = list.getSelectedRow();
        if (row < 0 || row >= (int) shown.size() || ! shown[(size_t) row].user) return;
        proc.presets.deleteUser (shown[(size_t) row].name);
        refresh();
    };
    for (auto* b : { &closeBtn, &saveBtn, &deleteBtn }) addAndMakeVisible (*b);
    list.setModel (this);
    list.setRowHeight (30);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff070917));
    addAndMakeVisible (list);
    refresh();
}

void PresetBrowser::refresh()
{
    all.clear();
    auto& pm = proc.presets;
    for (int i = 0; i < pm.getNumFactory(); ++i) all.push_back ({ pm.getFactoryName (i), pm.getFactoryCategory (i), pm.getFactoryTags (i), false, i });
    for (auto& n : pm.getUserNames()) all.push_back ({ n, "User", "", true, -1 });
    const auto q = search.getText().trim().toLowerCase();
    shown.clear();
    for (auto& e : all)
    {
        if (category == "Favourites" && ! pm.isFavourite (e.name)) continue;
        if (category != "All" && category != "Favourites" && e.category != category) continue;
        if (q.isNotEmpty() && ! (e.name.toLowerCase().contains (q) || e.tags.toLowerCase().contains (q) || e.category.toLowerCase().contains (q))) continue;
        shown.push_back (e);
    }
    list.updateContent();
    list.repaint();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) shown.size()) return;
    const auto& e = shown[(size_t) row];
    const bool current = e.name == proc.presets.currentName;
    g.setColour (selected ? juce::Colour (0xff1d2350) : (row % 2 ? juce::Colour (0xff0b0e22) : juce::Colour (0xff090c1c)));
    g.fillRect (0, 0, w, h);
    const bool fav = proc.presets.isFavourite (e.name);
    g.setColour (fav ? juce::Colour (0xffffd166) : theme::dim.withAlpha (0.5f));
    g.setFont (theme::font (16.0f, true));
    g.drawText (fav ? "*" : "+", 8, 0, 20, h, juce::Justification::centred);
    g.setColour (current ? theme::pulsar : theme::text);
    g.setFont (theme::font (14.0f, current));
    g.drawText (e.name, 36, 0, w / 2 - 36, h, juce::Justification::centredLeft);
    g.setColour (theme::dim); g.setFont (theme::font (12.0f));
    g.drawText (e.category, w / 2, 0, 110, h, juce::Justification::centredLeft);
    g.drawText (e.tags, w / 2 + 116, 0, w / 2 - 124, h, juce::Justification::centredLeft);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row < 0 || row >= (int) shown.size()) return;
    if (e.x < 30) { proc.presets.toggleFavourite (shown[(size_t) row].name); refresh(); return; }   // the star column
    load (row);
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent& e)
{
    if (e.x < 30) return;
    load (row);
    if (onClose) onClose();
}

void PresetBrowser::load (int row)
{
    const auto& e = shown[(size_t) row];
    if (e.user) proc.presets.loadUser (e.name); else proc.setCurrentProgram (e.factoryIndex);
    if (onLoaded) onLoaded();
    list.repaint();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    theme::paintPanel (g, getLocalBounds().toFloat(), theme::pulsar, "Presets");
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (14).withTrimmedTop (22);
    auto top = r.removeFromTop (30);
    closeBtn.setBounds (top.removeFromRight (80)); top.removeFromRight (8);
    deleteBtn.setBounds (top.removeFromRight (80)); top.removeFromRight (8);
    saveBtn.setBounds (top.removeFromRight (100)); top.removeFromRight (8);
    search.setBounds (top);
    r.removeFromTop (10);
    auto left = r.removeFromLeft (150);
    for (auto& b : catButtons) { b->setBounds (left.removeFromTop (30)); left.removeFromTop (6); }
    r.removeFromLeft (12);
    list.setBounds (r);
}
