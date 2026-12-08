#include "PluginEditor.h"
#include "BinaryData.h"

using namespace sc;

namespace
{
constexpr int kHeaderH = 56, kFooterH = 36;

// Small helper that places parameter controls on a page with one accent colour.
struct Builder
{
    Page& page;
    ScatteredAudioProcessor& proc;
    juce::Colour col;

    ParamKnob& knob (const juce::String& id, int x, int y, int w = 64, int h = 76)
    {
        return page.place (id, std::make_unique<ParamKnob> (proc, id, col), { x, y, w, h });
    }
    ParamKnob& small (const juce::String& id, int x, int y) { return knob (id, x, y, 56, 66); }
    ParamToggle& toggle (const juce::String& id, int x, int y, int w = 70, int h = 24, const juce::String& text = {})
    {
        return page.place (id, std::make_unique<ParamToggle> (proc, id, col, text), { x, y, w, h });
    }
    ParamCombo& combo (const juce::String& id, int x, int y, int w, int h = 24)
    {
        return page.place (id, std::make_unique<ParamCombo> (proc, id), { x, y, w, h });
    }
    void panel (const juce::String& itemId, const juce::String& title, juce::Rectangle<int> r, juce::Colour c = {})
    {
        page.place (itemId, std::make_unique<PanelBox> (title, c.isTransparent() ? col : c), r, true);
    }
    Caption& caption (const juce::String& itemId, const juce::String& text, juce::Rectangle<int> r, float size = 12.0f, juce::Colour c = theme::dim, bool bold = false)
    {
        return page.place (itemId, std::make_unique<Caption> (text, c, size, bold), r);
    }
    // FX slot: module picker + 6 generic knobs + mix + output (two rows of four)
    void fxSlot (const juce::String& prefix, int section, int x, int y, int pickerW = 270, int step = 66, bool compact = false)
    {
        page.place (prefix + ".type", std::make_unique<FxTypeButton> (proc, prefix, section, col), { x, y, pickerW, 24 });
        const int kw = compact ? 56 : 64, kh = compact ? 66 : 72;
        for (int k = 0; k < 8; ++k)
        {
            const juce::String id = k < 6 ? prefix + ".p" + juce::String (k + 1) : (k == 6 ? prefix + ".mix" : prefix + ".out");
            auto& kn = knob (id, x + (k % 4) * step, y + 28 + (k / 4) * (kh + 2), kw, kh);
            if (k < 6) kn.setFxSlot (prefix + ".type", section, k);
        }
    }
};
} // namespace

//==============================================================================
TrialOverlay::TrialOverlay()
{
    addAndMakeVisible (activate);
    addAndMakeVisible (getKey);
    activate.setColour (juce::TextButton::buttonOnColourId, theme::pulsar);
    activate.setToggleState (true, juce::dontSendNotification);
}

void TrialOverlay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xf4070a20)); g.fillRoundedRectangle (r, 14.0f);
    g.setColour (theme::pulsar); g.drawRoundedRectangle (r.reduced (1.0f), 14.0f, 1.5f);
    auto t = r.reduced (20.0f).withTrimmedBottom (70.0f);
    g.setColour (theme::text);
    g.setFont (theme::font (30.0f, true));
    g.drawText ("YOUR 30-DAY TRIAL HAS ENDED", t.removeFromTop (t.getHeight() * 0.58f), juce::Justification::centredBottom);
    t.removeFromTop (8.0f);
    g.setColour (theme::nebula);
    g.setFont (theme::font (15.0f, true));
    g.drawFittedText ("Scattered is muted. Enter your free OCR Audio license key to unlock it forever on this computer.",
                      t.toNearestInt(), juce::Justification::centredTop, 2);
}

void TrialOverlay::resized()
{
    auto r = getLocalBounds().reduced (20).removeFromBottom (54).withSizeKeepingCentre (500, 44);
    activate.setBounds (r.removeFromLeft (240));
    r.removeFromLeft (20);
    getKey.setBounds (r);
}

//==============================================================================
bool MainPanel::isDevBuild()
{
   #if SCATTERED_DEVMODE
    return true;
   #else
    return false;
   #endif
}

MainPanel::MainPanel (ScatteredAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    setWantsKeyboardFocus (true);
    loadLayouts();

    buildHeader();
    buildOrbit();
    buildNebula();
    buildCorona();
    buildPulsar();
    buildFooter();
    modPage.place ("matrix", std::make_unique<ModMatrixView> (proc), { 16, 8, 1248, 696 });

    addAndMakeVisible (header);
    addAndMakeVisible (footer);
    for (auto* pg : pages) addChildComponent (*pg);

    overlay.getPages = [this] { return std::vector<Page*> { &header, &footer, pages[(size_t) currentPage] }; };
    overlay.onSelect = [this] (const juce::String& id) { devBar.showSelection (id); };
    devBar.onExit = [this] { setDevMode (false); };
    addChildComponent (overlay);
    addChildComponent (devBar);

    addChildComponent (browser);
    browser.onClose = [this] { showBrowser (false); };
    browser.onLoaded = [this] { refreshPresetBox(); };
    proc.readoutSink = [safe = juce::Component::SafePointer<MainPanel> (this)] (const juce::String& n, const juce::String& v)
    {
        if (safe != nullptr) for (auto* r : safe->readouts) r->show (n, v);
    };

    addChildComponent (trialOverlay);
    trialOverlay.activate.onClick = [this] { showLicenseDialog(); };
    trialOverlay.getKey.onClick = [this] { juce::URL (proc.license.getConfig().websiteUrl).launchInDefaultBrowser(); };

    showPage (0);
    setSize (LayoutStore::kWidth, LayoutStore::kHeight);
    if (isDevBuild() && juce::SystemStats::getEnvironmentVariable ("SCATTERED_DEVMODE", {}) == "1") setDevMode (true);
    startTimerHz (10);
}

MainPanel::~MainPanel()
{
    stopTimer();
    proc.readoutSink = nullptr;
    // Close anything still open that points back at this window: dialogs, the message box, drag images, popup menus.
    messageBox.close();
    for (auto& d : dialogs) if (d != nullptr) delete d.getComponent();
    dialogs.clear();
    juce::PopupMenu::dismissAllActiveMenus();
    removeAllChildren();
    setLookAndFeel (nullptr);
}

void MainPanel::loadLayouts()
{
    layout.clear();
    // 1. the layout baked into this build (Source/gui/Layout.json)
    layout.loadJson (juce::String::createStringFromData (BinaryData::Layout_json, BinaryData::Layout_jsonSize));
    // 2. developer builds: your last saved dev-mode layout on this computer wins
    if (isDevBuild())
    {
        auto f = LayoutStore::userLayoutFile();
        if (f.existsAsFile()) layout.loadJson (f.loadFileAsString());
    }
}

//------------------------------------------------------------------------------ top bar
namespace
{
class LogoView : public juce::Component
{
public:
    LogoView() { img = juce::ImageCache::getFromMemory (BinaryData::ocr_crown_purple_png, BinaryData::ocr_crown_purple_pngSize); setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (theme::nebula.withAlpha (0.55f), r.getCentreX(), r.getCentreY(), theme::nebula.withAlpha (0.0f), r.getRight() + 6.0f, r.getCentreY(), true));
        g.fillEllipse (r.expanded (6.0f));
        if (img.isValid()) g.drawImage (img, r.reduced (3.0f), juce::RectanglePlacement::centred);
    }
private:
    juce::Image img;
};

// "SCATTERED" in a chrome-to-violet gradient with a soft glow, and "by OCR AUDIO" underneath.
class WordmarkView : public juce::Component
{
public:
    WordmarkView() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        juce::GlyphArrangement ga;
        ga.addFittedText (theme::font (r.getHeight() * 0.62f, true), "SCATTERED", r.getX(), r.getY(), r.getWidth(), r.getHeight() * 0.68f, juce::Justification::centredLeft, 1);
        juce::Path text; ga.createPath (text);
        for (int k = 3; k >= 1; --k)
        {
            g.setColour (theme::nebula.withAlpha (0.10f * (float) (4 - k)));
            g.strokePath (text, juce::PathStrokeType ((float) k * 2.5f));
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), theme::nebula.brighter (0.2f), 0, r.getY() + r.getHeight() * 0.68f, false));
        g.fillPath (text);
        g.setColour (theme::dim);
        g.setFont (theme::font (r.getHeight() * 0.24f, true));
        g.drawText ("by OCR AUDIO", r.withTrimmedTop (r.getHeight() * 0.68f), juce::Justification::centredLeft);
    }
};
}

void MainPanel::buildHeader()
{
    Builder b { header, proc, theme::text };
    header.place ("logo", std::make_unique<LogoView>(), { 12, 6, 44, 44 });
    header.place ("wordmark", std::make_unique<WordmarkView>(), { 62, 6, 170, 46 });

    static const char* names[] { "PERFORM", "NEBULA", "CORONA", "PULSAR", "MOD" };
    static const juce::Colour cols[] { theme::text, theme::nebula, theme::corona, theme::pulsar, theme::text };
    for (int i = 0; i < 5; ++i)
    {
        auto& t = tabs[(size_t) i];
        t.setButtonText (names[i]);
        t.setClickingTogglesState (true);
        t.setRadioGroupId (77);
        t.setColour (juce::TextButton::buttonOnColourId, cols[i]);
        t.onClick = [this, i] { showPage (i); };
        header.placeExternal ("tab" + juce::String (i), t, { 236 + i * 84, 14, 80, 28 });
    }

    presetName.setTooltip ("Browse presets");
    presetName.onClick = [this] { showBrowser (! browser.isVisible()); };
    prevBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); refreshPresetBox(); };
    nextBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); refreshPresetBox(); };
    saveBtn.onClick = [this] { savePresetDialog(); };
    header.placeExternal ("presetPrev", prevBtn, { 680, 14, 28, 28 });
    header.placeExternal ("preset", presetName, { 712, 14, 276, 28 });
    header.placeExternal ("presetNext", nextBtn, { 992, 14, 28, 28 });
    header.placeExternal ("presetSave", saveBtn, { 1024, 14, 52, 28 });

    licenseBadge.setTooltip ("Licence / activation");
    licenseBadge.setColour (juce::TextButton::buttonOnColourId, theme::danger);
    licenseBadge.onClick = [this] { showLicenseDialog(); };
    header.placeExternal ("license", licenseBadge, { 1088, 8, 176, 20 });

    devBtn.setClickingTogglesState (true);
    devBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffd166));
    devBtn.setTooltip ("DEV MODE: move and resize any control, then SAVE the layout (Ctrl+Shift+D)");
    devBtn.onClick = [this] { setDevMode (devBtn.getToggleState()); };
    header.placeExternal ("dev", devBtn, { 1088, 32, 48, 18 });
    devBtn.setVisible (isDevBuild());

    outMeter = std::make_unique<LevelMeter> ([this] { return proc.engine.outLevel.load(); }, theme::pulsar);
    header.placeExternal ("meter", *outMeter, { 1144, 38, 120, 6 });
    refreshPresetBox();
}

//------------------------------------------------------------------------------ bottom bar: chain + master
void MainPanel::buildFooter()
{
    Builder b { footer, proc, theme::text };
    b.combo ("g.order", 16, 6, 250, 24);
    b.toggle ("g.nebOn", 276, 6, 84, 24, "Nebula").setColour (juce::TextButton::buttonOnColourId, theme::nebula);
    b.toggle ("g.corOn", 364, 6, 84, 24, "Corona").setColour (juce::TextButton::buttonOnColourId, theme::corona);
    b.toggle ("g.pulOn", 452, 6, 84, 24, "Pulsar").setColour (juce::TextButton::buttonOnColourId, theme::pulsar);
    b.toggle ("g.gravity", 540, 6, 120, 24, "Gravity Well");
    footer.place ("g.shatter", std::make_unique<ParamHSlider> (proc, "g.shatter", theme::pulsar), { 676, 6, 140, 24 });
    footer.place ("g.in",  std::make_unique<ParamHSlider> (proc, "g.in",  theme::text), { 828, 6, 140, 24 });
    footer.place ("g.out", std::make_unique<ParamHSlider> (proc, "g.out", theme::text), { 976, 6, 140, 24 });
    footer.place ("g.mix", std::make_unique<ParamHSlider> (proc, "g.mix", theme::text), { 1124, 6, 140, 24 });
}

//------------------------------------------------------------------------------ shared pieces of the section pages
juce::TextButton& MainPanel::tabButton (Page& page, const juce::String& id, const juce::String& text, juce::Rectangle<int> r, juce::Colour c,
                                        std::function<void()> click, std::function<bool()> on)
{
    auto& b = page.place (id, std::make_unique<juce::TextButton> (text), r);
    b.setColour (juce::TextButton::buttonOnColourId, c);
    b.onClick = std::move (click);
    tabButtons.push_back ({ &b, std::move (on) });
    return b;
}

// Right-hand column of every section page: macros (or the XY pad), Amount + Dry/Wet, global sources, readout and meters.
void MainPanel::buildSidebar (Page& page, sc::Section s, juce::Colour c)
{
    Builder b { page, proc, c };
    static const char* titles[] { "", "Nebula", "Corona", "Pulsar" };
    const juce::String pre = s == SecNebula ? "n" : s == SecCorona ? "c" : "p";
    b.panel ("sidePanel", titles[(int) s], { 972, 8, 300, 700 });
    addDice (page, "dice", s, { 1186, 11, 80, 20 });
    if (s == SecPulsar)
    {
        page.place ("xy", std::make_unique<XYPad> (proc, "p.xyX", "p.xyY", false, c, "X engine B", "Y engine A"), { 988, 40, 268, 268 });
        page.place ("chipY", std::make_unique<ModSourceChip> (SecPulsar, 5, "XY Y"), { 1000, 314, 110, 22 });
        page.place ("chipX", std::make_unique<ModSourceChip> (SecPulsar, 4, "XY X"), { 1136, 314, 110, 22 });
        b.caption ("xyHelp", "Drag XY Y onto engine A controls and XY X onto engine B controls, then play the pad.", { 988, 344, 268, 44 }, 12.0f);
    }
    else
    {
        b.knob (pre + ".macro1", 1052, 40, 140, 152);
        page.place ("chipM1", std::make_unique<ModSourceChip> (s, 2, "Macro 1"), { 1072, 196, 100, 22 });
        b.knob (pre + ".macro2", 1052, 228, 140, 152);
        page.place ("chipM2", std::make_unique<ModSourceChip> (s, 3, "Macro 2"), { 1072, 384, 100, 22 });
    }
    b.knob (pre + ".amount", 988, 412, 70, 86);
    b.caption ("mixCap", "DRY / WET", { 1068, 422, 188, 14 }, 11.0f, theme::dim, true);
    page.place (pre + ".mixSlider", std::make_unique<ParamHSlider> (proc, pre + ".mix", c), { 1068, 440, 188, 28 });
    if (s == SecNebula) b.toggle ("n.reverse", 1068, 474, 188, 22, "Reverse");

    b.caption ("globalCap", "GLOBAL SOURCES  (drag onto any knob)", { 988, 504, 268, 14 }, 11.0f, theme::dim, true);
    page.place ("chipFollow", std::make_unique<ModSourceChip> (SecGlobal, 0, "Follower"), { 988, 522, 128, 22 });
    page.place ("chipTrans", std::make_unique<ModSourceChip> (SecGlobal, 1, "Transient"), { 1128, 522, 128, 22 });
    page.place ("chipScatter", std::make_unique<ModSourceChip> (SecGlobal, 2, "Scatter"), { 988, 548, 128, 22 });
    page.place ("chipGrains", std::make_unique<ModSourceChip> (SecGlobal, 3, "Grains"), { 1128, 548, 128, 22 });
    auto& ro = page.place ("readout", std::make_unique<ReadoutPane>(), { 988, 580, 200, 120 });
    readouts.push_back (&ro);
    page.place ("meterIn", std::make_unique<VMeter> ([this] { return proc.engine.inLevel.load(); }, "IN"), { 1196, 580, 32, 120 });
    page.place ("meterOut", std::make_unique<VMeter> ([this] { return proc.engine.outLevel.load(); }, "OUT"), { 1234, 580, 32, 120 });
}

// One envelope panel: source chip, power, rate, humanize, sync + division, and the drawable envelope (with Shapes / Random / Clear).
void MainPanel::buildModPanel (Page& page, sc::Section s, int env, int x, int y, juce::Colour c)
{
    Builder b { page, proc, c };
    const juce::String pre = juce::String (s == SecNebula ? "n" : "c") + ".env" + juce::String (env + 1);
    b.panel (pre + "Panel", "", { x, y, 476, 144 });
    page.place (pre + ".chip", std::make_unique<ModSourceChip> (s, env, "Env " + juce::String (env + 1)), { x + 8, y + 6, 72, 22 });
    page.place (pre + ".power", std::make_unique<PowerToggle> (proc, pre + ".on", c), { x + 86, y + 6, 22, 22 });
    b.small (pre + ".rate", x + 6, y + 32); b.small (pre + ".hum", x + 60, y + 32);
    b.toggle (pre + ".sync", x + 6, y + 104, 52, 20, "Sync");
    b.combo (pre + ".div", x + 60, y + 104, 54, 20);
    page.place (pre + ".editor", std::make_unique<EnvEditor> (proc, (s == SecNebula ? 0 : 2) + env, c), { x + 118, y + 2, 354, 140 });
}

// The bottom-right area with XY / FX / OUTPUT tabs (Nebula and Corona).
void MainPanel::buildXyArea (Page& page, sc::Section s, juce::Colour c)
{
    Builder b { page, proc, c };
    const int sec = (int) s;
    b.panel ("xyPanel", "", { 492, 416, 472, 292 });
    auto tab = [this, sec] (int i) { return [this, sec, i] { return xyTab[(size_t) sec] == i; }; };
    tabButton (page, "tabXY",  "XY",     { 500, 422, 80, 22 }, c, [this, sec] { xyTab[(size_t) sec] = 0; }, tab (0));
    tabButton (page, "tabFX",  "FX",     { 584, 422, 80, 22 }, c, [this, sec] { xyTab[(size_t) sec] = 1; }, tab (1));
    tabButton (page, "tabOUT", "OUTPUT", { 668, 422, 80, 22 }, c, [this, sec] { xyTab[(size_t) sec] = 2; }, tab (2));

    const juce::String pre = s == SecNebula ? "n" : "c";
    when (page.place ("xy", std::make_unique<XYPad> (proc, pre + ".macro1", pre + ".macro2", true, c, "Macro 1", "Macro 2"), { 578, 448, 300, 254 }), tab (0));

    const juce::String slots[2] { s == SecNebula ? "n.fx1" : "c.fxA", s == SecNebula ? "n.fx2" : "c.fxB" };
    for (int k = 0; k < 2; ++k)
    {
        const int x = 500 + k * 232;
        when (page.place (slots[k] + ".type", std::make_unique<FxTypeButton> (proc, slots[k], sec, c), { x, 450, 194, 22 }), tab (1));
        when (page.place (slots[k] + ".power", std::make_unique<PowerToggle> (proc, slots[k] + ".on", c), { x + 198, 450, 22, 22 }), tab (1));
        for (int i = 0; i < 8; ++i)
        {
            const juce::String id = i < 6 ? slots[k] + ".p" + juce::String (i + 1) : (i == 6 ? slots[k] + ".mix" : slots[k] + ".out");
            auto& kn = b.knob (id, x + (i % 3) * 74, 478 + (i / 3) * 74, 66, 72);
            if (i < 6) kn.setFxSlot (slots[k] + ".type", sec, i);
            when (kn, tab (1));
        }
    }
    if (s == SecNebula)
    {
        const char* ids[] { "n.hp", "n.lp", "n.comp", "n.in", "n.out" };
        for (int i = 0; i < 5; ++i) when (b.knob (ids[i], 508 + i * 88, 470, 84, 100), tab (2));
        when (b.caption ("outHelp", "Output filters and glue compression after the FX, then the section's output level.", { 508, 590, 440, 40 }, 12.0f), tab (2));
    }
    else
    {
        const char* ids[] { "c.hp", "c.lp", "c.comp", "c.in", "c.out" };
        for (int i = 0; i < 5; ++i) when (b.knob (ids[i], 508 + i * 88, 470, 84, 100), tab (2));
    }
}

//------------------------------------------------------------------------------ PERFORM: the big picture
void MainPanel::buildOrbit()
{
    Builder b { orbit, proc, theme::text };
    b.panel ("wellPanel", "", { 16, 8, 1248, 456 });
    orbit.place ("well", std::make_unique<GravityWell> (proc), { 240, 14, 800, 446 });
    auto& ro = orbit.place ("readout", std::make_unique<ReadoutPane>(), { 32, 24, 200, 70 });
    readouts.push_back (&ro);
    b.caption ("globalCap", "GLOBAL SOURCES", { 32, 104, 200, 14 }, 11.0f, theme::dim, true);
    orbit.place ("chipFollow", std::make_unique<ModSourceChip> (SecGlobal, 0, "Follower"), { 32, 122, 100, 22 });
    orbit.place ("chipTrans",  std::make_unique<ModSourceChip> (SecGlobal, 1, "Transient"), { 32, 148, 100, 22 });
    orbit.place ("chipGrains", std::make_unique<ModSourceChip> (SecGlobal, 3, "Grains"), { 32, 174, 100, 22 });
    b.small ("g.followRel", 140, 118); b.small ("g.transSens", 140, 190);
    b.caption ("wellHelp", "Turn on Gravity Well (bottom bar), then drag the planet toward a star.", { 32, 400, 190, 50 }, 12.0f);

    b.caption ("mixCap", "DRY / WET", { 1048, 24, 200, 16 }, 11.0f, theme::dim, true);
    orbit.place ("g.mixBig", std::make_unique<ParamHSlider> (proc, "g.mix", theme::text), { 1048, 42, 200, 30 });
    b.knob ("g.scatter", 1078, 96, 140, 156);
    orbit.place ("chipScatter", std::make_unique<ModSourceChip> (SecGlobal, 2, "Scatter"), { 1098, 256, 100, 22 });
    b.caption ("scatterHelp", "Scatter brings every section in at once. Drag its chip onto knobs to move them with it.", { 1058, 286, 190, 52 }, 12.0f);
    b.toggle ("g.classic", 1058, 350, 190, 26, "Classic routing");
    b.caption ("classicHelp", "On: each source stays in its own section (and engine). Off: any source can move any knob.", { 1058, 380, 190, 64 }, 12.0f);

    struct Card { const char* title; juce::Colour col; const char* k1; const char* k2; const char* amt; };
    const Card cards[] {
        { "Nebula  -  grains", theme::nebula, "n.macro1", "n.macro2", "n.amount" },
        { "Corona  -  heat",   theme::corona, "c.macro1", "c.macro2", "c.amount" },
        { "Pulsar  -  rhythm", theme::pulsar, "p.xyY", "p.xyX", "p.amount" } };
    for (int i = 0; i < 3; ++i)
    {
        const int x = 16 + i * 420;
        Builder c { orbit, proc, cards[i].col };
        c.panel ("card" + juce::String (i), cards[i].title, { x, 476, 408, 224 });
        c.knob (cards[i].k1, x + 24, 514, 100, 116);
        c.knob (cards[i].k2, x + 150, 514, 100, 116);
        c.knob (cards[i].amt, x + 276, 514, 100, 116);
        addDice (orbit, "dice" + juce::String (i), (sc::Section) (i + 1), { x + 320, 480, 80, 20 });
        const juce::Rectangle<int> mini { x + 20, 636, 368, 56 };
        if (i == 0) orbit.place ("miniGrains", std::make_unique<GrainScope> (proc), mini);
        else if (i == 1) orbit.place ("miniHeat", std::make_unique<DistortionView> (proc, 0), mini);
        else orbit.place ("miniRhythm", std::make_unique<StepEditor> (proc, 0), mini.withTrimmedTop (-10));
    }
}

//------------------------------------------------------------------------------ NEBULA: grain controls, envelopes, XY / FX / OUTPUT, sidebar
void MainPanel::buildNebula()
{
    Builder b { nebula, proc, theme::nebula };
    b.panel ("grainPanel", "Grain controls", { 8, 8, 956, 400 });

    // stretch column
    nebula.place ("n.stretch", std::make_unique<PowerToggle> (proc, "n.stretch", theme::nebula), { 22, 38, 22, 22 });
    b.caption ("capStretch", "STRETCH", { 48, 40, 120, 18 }, 12.0f, theme::text, true);
    b.knob ("n.speed", 30, 64, 120, 128);
    b.toggle ("n.speedSync", 55, 196, 70, 20, "Sync");
    b.knob ("n.retrig", 30, 226, 120, 128);

    // grain grid
    const char* row1[] { "n.offset", "n.density", "n.size", "n.pitch", "n.pan", "n.shape" };
    for (int k = 0; k < 6; ++k) b.knob (row1[k], 190 + k * 106, 36, 96, 114);
    const char* row2[] { "n.count", "n.densRnd", "n.sizeRnd", "n.pitchRnd", "n.panRnd" };
    for (int k = 0; k < 5; ++k) b.knob (row2[k], 202 + k * 106, 156, 72, 86);
    b.combo ("n.offsetLock", 190, 250, 96, 22);
    b.toggle ("n.densSync", 296, 250, 44, 22, "Sync");
    b.combo ("n.densDiv", 342, 250, 60, 22);
    b.combo ("n.sizeLock", 412, 250, 96, 22);
    b.combo ("n.scale", 518, 250, 140, 22);
    nebula.place ("n.trigMode", std::make_unique<ChoiceSegment> (proc, "n.trigMode", juce::StringArray { "Free", "Transient", "Steps" }, theme::nebula), { 666, 250, 156, 22 });
    b.caption ("capOff", "Offset lock", { 190, 274, 96, 14 }, 11.0f);
    b.caption ("capDens", "Density sync", { 296, 274, 106, 14 }, 11.0f);
    b.caption ("capSize", "Size lock", { 412, 274, 96, 14 }, 11.0f);
    b.caption ("capScale", "Scale", { 518, 274, 140, 14 }, 11.0f);
    b.caption ("capTrig", "Grain trigger", { 666, 274, 156, 14 }, 11.0f);
    nebula.place ("scope", std::make_unique<GrainScope> (proc), { 190, 296, 632, 62 });
    nebula.place ("n.gMixSlider", std::make_unique<ParamHSlider> (proc, "n.gMix", theme::nebula), { 190, 366, 632, 26 });

    // grain delay column
    nebula.place ("n.delayOn", std::make_unique<PowerToggle> (proc, "n.delayOn", theme::nebula), { 834, 38, 22, 22 });
    b.caption ("capDelay", "GRAIN DELAY", { 860, 40, 100, 18 }, 12.0f, theme::text, true);
    b.knob ("n.time", 846, 60, 100, 112);
    b.toggle ("n.timeSync", 846, 174, 46, 20, "Sync");
    b.combo ("n.timeDiv", 896, 174, 58, 20);
    b.knob ("n.fb", 846, 198, 100, 112);
    b.small ("n.fbHp", 840, 316); b.small ("n.fbLp", 900, 316);

    buildModPanel (nebula, SecNebula, 0, 8, 416, theme::nebula);
    buildModPanel (nebula, SecNebula, 1, 8, 564, theme::nebula);
    buildXyArea (nebula, SecNebula, theme::nebula);
    buildSidebar (nebula, SecNebula, theme::nebula);
}

//------------------------------------------------------------------------------ CORONA: spectrum, stage, distortion, width/FX, envelopes, XY, sidebar
void MainPanel::buildCorona()
{
    Builder b { corona, proc, theme::corona };
    corona.place ("spectrum", std::make_unique<SpectrumView> (proc, [this] { return coronaStage; }, [this] (int st) { coronaStage = st; }), { 8, 8, 956, 156 });

    b.panel ("stagePanel", "", { 8, 172, 184, 236 });
    b.panel ("distPanel", "", { 200, 172, 560, 236 });
    b.panel ("sidePanelStage", "", { 768, 172, 196, 236 });
    for (int i = 0; i < 3; ++i)
        tabButton (corona, "stageTab" + juce::String (i + 1), "0" + juce::String (i + 1), { 16 + i * 56, 178, 52, 22 }, theme::corona,
                   [this, i] { coronaStage = i; }, [this, i] { return coronaStage == i; });
    tabButton (corona, "tabWidth", "WIDTH", { 776, 178, 58, 22 }, theme::corona, [this] { coronaSideTab = 0; }, [this] { return coronaSideTab == 0; });
    tabButton (corona, "tabStageFx", "FX", { 838, 178, 56, 22 }, theme::corona, [this] { coronaSideTab = 1; }, [this] { return coronaSideTab == 1; });
    tabButton (corona, "tabTone", "TONE", { 898, 178, 58, 22 }, theme::corona, [this] { coronaSideTab = 2; }, [this] { return coronaSideTab == 2; });
    when (b.knob ("c.toneLo", 782, 214, 80, 96), [this] { return coronaSideTab == 2; });
    when (b.knob ("c.toneHi", 870, 214, 80, 96), [this] { return coronaSideTab == 2; });
    when (b.caption ("toneHelp", "Low and high shelves (500 Hz / 5 kHz) after the three stages are summed.", { 782, 318, 170, 60 }, 11.5f), [this] { return coronaSideTab == 2; });

    for (int st = 0; st < 3; ++st)
    {
        const juce::String pre = "c.s" + juce::String (st + 1);
        auto sel = [this, st] { return coronaStage == st; };
        auto widthTab = [this, st] { return coronaStage == st && coronaSideTab == 0; };
        auto fxTab = [this, st] { return coronaStage == st && coronaSideTab == 1; };

        when (corona.place (pre + ".power", std::make_unique<PowerToggle> (proc, pre + ".on", theme::corona), { 16, 208, 22, 22 }), sel);
        when (b.toggle (pre + ".solo", 44, 208, 56, 22, "Solo"), sel);
        when (b.knob (pre + ".low", 16, 236, 80, 96), sel);
        when (b.knob (pre + ".high", 100, 236, 80, 96), sel);
        when (b.toggle (pre + ".split", 16, 338, 168, 22, "Band split"), sel);
        when (b.toggle (pre + ".refilter", 16, 366, 168, 22, "Refilter"), sel);

        when (b.combo (pre + ".type", 210, 178, 190, 22), sel);
        for (int d = 0; d < 2; ++d)
        {
            auto& btn = corona.place (pre + (d == 0 ? ".prev" : ".next"), std::make_unique<juce::TextButton> (d == 0 ? "<" : ">"), { 404 + d * 24, 178, 22, 22 });
            btn.onClick = [this, pre, d]
            {
                if (auto* prm = proc.apvts.getParameter (pre + ".type"))
                {
                    const int cur = (int) proc.apvts.getRawParameterValue (pre + ".type")->load();
                    const int next = (cur + (d == 0 ? 18 : 1)) % 19;
                    prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) next)); prm->endChangeGesture();
                }
            };
            when (btn, sel);
        }
        when (b.toggle (pre + ".auto", 456, 178, 50, 22, "Auto"), sel);
        when (b.toggle (pre + ".fbSync", 510, 178, 48, 22, "Sync"), sel);
        when (b.combo (pre + ".fbDiv", 562, 178, 64, 22), sel);
        when (b.toggle (pre + ".follow", 630, 178, 62, 22, "Follow"), sel);
        when (b.knob (pre + ".drive", 210, 206, 76, 96), sel);
        when (b.knob (pre + ".dOut", 210, 306, 76, 96), sel);
        when (corona.place (pre + ".view", std::make_unique<DistortionView> (proc, st), { 292, 208, 180, 194 }), sel);
        const char* grid[] { ".shape", ".depth", ".fbTime", ".rel", ".freq", ".clip", ".fb", ".level" };
        for (int k = 0; k < 8; ++k) when (b.knob (pre + grid[k], 480 + (k % 4) * 70, 206 + (k / 4) * 100, 68, 96), sel);

        when (corona.place (pre + ".widthView", std::make_unique<WidthView> (proc, [this] { return coronaStage; }), { 776, 206, 180, 96 }), widthTab);
        when (b.knob (pre + ".sides", 782, 306, 80, 96), widthTab);
        when (b.knob (pre + ".width", 870, 306, 80, 96), widthTab);

        when (corona.place (pre + ".fx.type", std::make_unique<FxTypeButton> (proc, pre + ".fx", SecCorona, theme::corona), { 776, 206, 154, 22 }), fxTab);
        when (corona.place (pre + ".fx.power", std::make_unique<PowerToggle> (proc, pre + ".fx.on", theme::corona), { 934, 206, 22, 22 }), fxTab);
        for (int i = 0; i < 8; ++i)
        {
            const juce::String id = i < 6 ? pre + ".fx.p" + juce::String (i + 1) : (i == 6 ? pre + ".fx.mix" : pre + ".fx.out");
            auto& kn = b.knob (id, 778 + (i % 3) * 60, 230 + (i / 3) * 59, 56, 58);
            if (i < 6) kn.setFxSlot (pre + ".fx.type", SecCorona, i);
            when (kn, fxTab);
        }
    }

    buildModPanel (corona, SecCorona, 0, 8, 416, theme::corona);
    buildModPanel (corona, SecCorona, 1, 8, 564, theme::corona);
    buildXyArea (corona, SecCorona, theme::corona);
    buildSidebar (corona, SecCorona, theme::corona);
}

//------------------------------------------------------------------------------ PULSAR: two engines with rhythm orbs and FX chains, rhythm editor, FX editor, sidebar
void MainPanel::buildPulsar()
{
    Builder b { pulsar, proc, theme::pulsar };
    for (int e = 0; e < 2; ++e)
    {
        const int x0 = e == 0 ? 8 : 664;
        const juce::String E = e == 0 ? "A" : "B", pre = "p." + E;
        b.panel ("engine" + E + "Panel", "Engine " + E, { x0, 8, 300, 400 });
        for (int k = 0; k < 2; ++k)
        {
            const int r = e * 2 + k;
            pulsar.place ("orb" + juce::String (r + 1), std::make_unique<RhythmOrb> (proc, r, [this] (int rr) { pulsarRhythm = rr; }, [this] { return pulsarRhythm; }),
                          { x0 + 8 + k * 146, 36, 138, 156 });
        }
        for (int sl = 0; sl < 4; ++sl)
        {
            const int id = e * 4 + sl;
            pulsar.place (pre + ".fx" + juce::String (sl + 1) + ".row",
                          std::make_unique<FxSlotRow> (proc, pre + ".fx" + juce::String (sl + 1), SecPulsar, theme::pulsar, id,
                                                       [this] (int i) { pulsarSlot = i; }, [this] { return pulsarSlot; }),
                          { x0 + 8, 200 + sl * 40, 200, 36 });
        }
        b.knob (pre + ".vol", x0 + 214, 200, 80, 96);
        b.knob (pre + ".pan", x0 + 214, 300, 80, 96);
        b.toggle (pre + ".on", x0 + 8, 364, 60, 22, "On");
        b.toggle (pre + ".mute", x0 + 72, 364, 60, 22, "Mute");
        pulsar.place (pre + ".meter", std::make_unique<LevelMeter> ([this, e] { return proc.engine.engineLevel[e].load(); }, theme::pulsar),
                      juce::Rectangle<int> { x0 + 140, 372, 66, 6 });
    }

    // rhythm editor (shows the selected rhythm; controls follow its type)
    b.panel ("rhythmPanel", "Rhythm", { 316, 8, 340, 400 });
    for (int r = 0; r < 4; ++r)
    {
        const juce::String pre = "p.r" + juce::String (r + 1);
        auto typeRaw = proc.apvts.getRawParameterValue (pre + ".type");
        auto sel = [this, r] { return pulsarRhythm == r; };
        auto isType = [this, r, typeRaw] (int t) { return [this, r, typeRaw, t] { return pulsarRhythm == r && (int) typeRaw->load() == t; }; };
        auto timed = [this, r, typeRaw] { return pulsarRhythm == r && (int) typeRaw->load() != Rhythm::Sidechain; };
        when (pulsar.place (pre + ".typeSeg", std::make_unique<ChoiceSegment> (proc, pre + ".type", juce::StringArray { "LFO", "Step", "Sidechain" }, theme::pulsar), { 326, 36, 320, 24 }), sel);
        when (pulsar.place (pre + ".editor", std::make_unique<StepEditor> (proc, r), { 326, 66, 320, 150 }), sel);
        // step
        when (b.knob (pre + ".steps", 326, 222, 70, 86), isType (Rhythm::Step));
        when (b.knob (pre + ".swing", 402, 222, 70, 86), isType (Rhythm::Step));
        when (b.caption (pre + ".capShape", "Step shape", { 480, 224, 166, 14 }, 11.0f), isType (Rhythm::Step));
        when (pulsar.place (pre + ".stepShapeSeg", std::make_unique<ChoiceSegment> (proc, pre + ".stepShape", juce::StringArray { "Pluck", "Decay", "Swell", "Square" }, theme::pulsar),
                            { 480, 242, 166, 24 }), isType (Rhythm::Step));
        // lfo
        when (b.knob (pre + ".phase", 326, 222, 70, 86), isType (Rhythm::LFO));
        when (b.knob (pre + ".chaos", 402, 222, 70, 86), isType (Rhythm::LFO));
        when (b.caption (pre + ".capLfo", "Shape", { 480, 224, 166, 14 }, 11.0f), isType (Rhythm::LFO));
        when (b.combo (pre + ".shape", 480, 242, 166, 24), isType (Rhythm::LFO));
        // sidechain
        for (int k = 0; k < 4; ++k)
        {
            const char* ids[] { ".atk", ".rel", ".gain", ".offset" };
            when (b.knob (pre + ids[k], 326 + k * 80, 222, 72, 86), isType (Rhythm::Sidechain));
        }
        when (pulsar.place (pre + ".scModeSeg", std::make_unique<ChoiceSegment> (proc, pre + ".scMode", juce::StringArray { "Boost", "Duck" }, theme::pulsar), { 326, 330, 150, 24 }),
              isType (Rhythm::Sidechain));
        when (b.toggle (pre + ".full", 486, 330, 120, 24, "Full range"), isType (Rhythm::Sidechain));
        // tempo rhythms
        when (b.caption (pre + ".capRate", "Rate", { 326, 314, 150, 14 }, 11.0f), timed);
        when (b.combo (pre + ".rate", 326, 330, 150, 24), timed);
        when (b.knob (pre + ".flux", 560, 310, 70, 86), timed);
    }

    // FX editor for the selected slot
    b.panel ("fxEditPanel", "", { 8, 416, 956, 292 });
    fxEditorTitle = &b.caption ("fxEditTitle", "", { 24, 424, 600, 22 }, 14.0f, theme::pulsar, true);
    b.caption ("fxEditHelp", "Click a slot in either engine's FX chain to edit it here. Drag a rhythm's number (on its orb) onto any knob.", { 24, 660, 900, 30 }, 12.0f);
    for (int id = 0; id < 8; ++id)
    {
        const juce::String slot = juce::String ("p.") + (id < 4 ? "A" : "B") + ".fx" + juce::String (id % 4 + 1);
        auto sel = [this, id] { return pulsarSlot == id; };
        for (int i = 0; i < 8; ++i)
        {
            const juce::String pid = i < 6 ? slot + ".p" + juce::String (i + 1) : (i == 6 ? slot + ".mix" : slot + ".out");
            auto& kn = b.knob (pid, 24 + i * 116, 470, 100, 128);
            if (i < 6) kn.setFxSlot (slot + ".type", SecPulsar, i);
            when (kn, sel);
        }
    }
    buildSidebar (pulsar, SecPulsar, theme::pulsar);
}

//------------------------------------------------------------------------------
void MainPanel::showPage (int index)
{
    currentPage = juce::jlimit (0, 4, index);
    for (int i = 0; i < 5; ++i)
    {
        pages[(size_t) i]->setVisible (i == currentPage);
        tabs[(size_t) i].setToggleState (i == currentPage, juce::dontSendNotification);
    }
    overlay.clearSelection();
    devBar.showSelection ({});
    overlay.toFront (false);
    devBar.toFront (false);
    if (trialOverlay.isVisible()) trialOverlay.toFront (false);
}

void MainPanel::setDevMode (bool on)
{
    devMode = on && isDevBuild();
    devBtn.setToggleState (devMode, juce::dontSendNotification);
    overlay.setVisible (devMode);
    devBar.setVisible (devMode);
    if (devMode) { overlay.toFront (true); devBar.toFront (false); overlay.grabKeyboardFocus(); }
    overlay.clearSelection();
    devBar.showSelection ({});
}

bool MainPanel::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('d', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0) && isDevBuild())
    {
        setDevMode (! devMode);
        return true;
    }
    return false;
}

void MainPanel::paint (juce::Graphics& g)
{
    // The sky never changes, so it is drawn once into an image at the current screen scale and reused.
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = juce::roundToInt ((float) getWidth() * scale), h = juce::roundToInt ((float) getHeight() * scale);
    if (skyCache.getWidth() != w || skyCache.getHeight() != h)
    {
        skyCache = juce::Image (juce::Image::RGB, juce::jmax (1, w), juce::jmax (1, h), false);
        juce::Graphics sg (skyCache);
        sg.addTransform (juce::AffineTransform::scale (scale));
        theme::paintSky (sg, getLocalBounds().toFloat());
    }
    g.drawImage (skyCache, getLocalBounds().toFloat());
    g.setColour (juce::Colour (0xf0070916));
    g.fillRect (0, 0, getWidth(), kHeaderH);
    g.fillRect (0, getHeight() - kFooterH, getWidth(), kFooterH);
    g.setColour (juce::Colour (0xff222a55));
    g.drawHorizontalLine (kHeaderH - 1, 0.0f, (float) getWidth());
    g.drawHorizontalLine (getHeight() - kFooterH, 0.0f, (float) getWidth());
}

void MainPanel::resized()
{
    header.setBounds (0, 0, getWidth(), kHeaderH);
    footer.setBounds (0, getHeight() - kFooterH, getWidth(), kFooterH);
    for (auto* pg : pages) pg->setBounds (0, kHeaderH, getWidth(), getHeight() - kHeaderH - kFooterH);
    overlay.setBounds (getLocalBounds());
    devBar.setBounds (layout.get ("devbar/bar", { 160, getHeight() - kFooterH - 64, 1110, 58 }));
    trialOverlay.setBounds (getLocalBounds().withSizeKeepingCentre (700, 260));
    browser.setBounds (layout.get ("browser/panel", { 190, 64, 900, 600 }));
}

void MainPanel::timerCallback()
{
    const auto badge = proc.license.describe();
    if (licenseBadge.getButtonText() != badge) licenseBadge.setButtonText (badge);
    licenseBadge.setToggleState (proc.license.shouldSilence(), juce::dontSendNotification);
    const bool expired = proc.license.shouldSilence();
    if (trialOverlay.isVisible() != expired) { trialOverlay.setVisible (expired); if (expired) trialOverlay.toFront (false); }

    // State-driven visibility: selected stage / rhythm / FX slot / tabs / rhythm type
    for (auto& [comp, fn] : conditional) { const bool v = fn(); if (comp->isVisible() != v) comp->setVisible (v); }
    for (auto& t : tabButtons) t.button->setToggleState (t.on(), juce::dontSendNotification);
    if (fxEditorTitle != nullptr)
    {
        const juce::String slot = juce::String ("p.") + (pulsarSlot < 4 ? "A" : "B") + ".fx" + juce::String (pulsarSlot % 4 + 1);
        const auto& list = sc::sectionFxList (sc::SecPulsar);
        const int type = list[(size_t) juce::jlimit (0, (int) list.size() - 1, (int) proc.apvts.getRawParameterValue (slot + ".type")->load())];
        fxEditorTitle->setText (juce::String ("ENGINE ") + (pulsarSlot < 4 ? "A" : "B") + "   FX " + juce::String (pulsarSlot % 4 + 1) + "   " + juce::String (sc::fxTypeName (type)).toUpperCase());
    }
    if (presetName.getButtonText() != proc.presets.currentName) presetName.setButtonText (proc.presets.currentName);
}

void MainPanel::refreshPresetBox()
{
    presetName.setButtonText (proc.presets.currentName);
    if (browser.isVisible()) browser.refresh();
}

void MainPanel::showBrowser (bool show)
{
    if (show) { browser.refresh(); browser.setVisible (true); browser.toFront (true); }
    else browser.setVisible (false);
}

void MainPanel::addDice (Page& page, const juce::String& id, sc::Section s, juce::Rectangle<int> r)
{
    auto& b = page.place (id, std::make_unique<juce::TextButton> ("Dice"), r);
    b.setTooltip ("Randomise this section inside safe, musical ranges (levels and mix stay put)");
    b.onClick = [this, s] { randomizer::section (proc, s); proc.presets.currentName = proc.presets.currentName.upToFirstOccurrenceOf (" *", false, false) + " *"; refreshPresetBox(); };
}

void MainPanel::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It's saved in your OCR Audio/Scattered/Presets folder.", juce::MessageBoxIconType::NoIcon, this);
    dialogs.add (w);
    w->addTextEditor ("name", proc.presets.currentName == "Init" ? juce::String() : proc.presets.currentName, "Preset name");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<MainPanel> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        if (safe->proc.presets.saveUser (w->getTextEditorContents ("name"))) safe->refreshPresetBox();
    }), true);
}

void MainPanel::showLicenseDialog()
{
    using State = ocr::LicenseClient::State;
    auto& lic = proc.license;
    juce::Component::SafePointer<MainPanel> safeThis (this);

    if (lic.getState() == State::DeveloperBuild)
    {
        messageBox = juce::AlertWindow::showScopedAsync (juce::MessageBoxOptions().withTitle ("Developer build")
            .withMessage ("Licensing isn't connected in this build, so everything works with no limits.\n\n"
                          "To switch it on: open Scattered-Builder.bat, click LICENSE SETUP and press APPLY, then rebuild. "
                          "That enables the 30-day trial and your OCRA license keys.")
            .withButton ("OK").withAssociatedComponent (this), nullptr);
        return;
    }
    if (lic.getState() == State::Licensed)
    {
        messageBox = juce::AlertWindow::showScopedAsync (juce::MessageBoxOptions().withTitle ("Scattered is activated")
            .withMessage ("Licensed to " + lic.getLicensedTo() + "\nKey: " + lic.getLicenseKey()
                          + "\n\nUnlocked forever on this computer, and so is every other OCR Audio plugin. Thank you for supporting OCR Audio!"
                          + "\n\n(Moving to a new computer? Contact OCR Audio support and we'll free your key.)")
            .withButton ("Remove from this computer").withButton ("OK").withAssociatedComponent (this),
            [safeThis] (int r) { if (r == 1 && safeThis != nullptr) safeThis->proc.license.removeFromThisComputer(); });
        return;
    }
    const auto intro = lic.getState() == State::TrialExpired
        ? juce::String ("Your 30-day trial has ended and Scattered is muted.\nPaste your free license key to unlock it forever on this computer.")
        : "Trial: " + juce::String (lic.trialDaysLeft()) + " days left, everything unlocked.\nPaste your free license key to unlock Scattered forever on this computer.";
    auto* w = new juce::AlertWindow ("Activate Scattered", intro, juce::MessageBoxIconType::NoIcon, this);
    dialogs.add (w);
    w->addTextEditor ("key", "", "License key (OCRA-XXXX-XXXX-XXXX)");
    w->addButton ("Activate", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Get a free key", 2);
    w->addButton ("Later", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, w] (int result)
    {
        if (safeThis == nullptr) return;
        if (result == 2) { juce::URL (safeThis->proc.license.getConfig().websiteUrl).launchInDefaultBrowser(); return; }
        if (result == 1) safeThis->startActivation (w->getTextEditorContents ("key"));
    }), true);
}

void MainPanel::startActivation (const juce::String& key)
{
    juce::Component::SafePointer<MainPanel> safeThis (this);
    if (! ocr::LicenseClient::looksLikeKey (key))
    {
        messageBox = juce::AlertWindow::showScopedAsync (juce::MessageBoxOptions().withTitle ("That doesn't look like a key")
            .withMessage ("License keys look like  OCRA-XXXX-XXXX-XXXX.  Copy it from your download email or the download page.")
            .withButton ("Try again").withAssociatedComponent (this),
            [safeThis] (int) { if (safeThis != nullptr) safeThis->showLicenseDialog(); });
        return;
    }
    auto* busy = new juce::AlertWindow ("Activating Scattered", "Contacting the OCR Audio license server...", juce::MessageBoxIconType::NoIcon, this);
    dialogs.add (busy);
    busy->enterModalState (true, nullptr, true);
    juce::Component::SafePointer<juce::AlertWindow> busySafe (busy);
    proc.license.activateAsync (key, [safeThis, busySafe] (ocr::LicenseClient::ActivationResult r)
    {
        if (busySafe != nullptr) busySafe->exitModalState (0);
        if (safeThis == nullptr) return;
        safeThis->messageBox = juce::AlertWindow::showScopedAsync (juce::MessageBoxOptions()
            .withTitle (r.ok ? "Activated - thank you!" : "Activation didn't work")
            .withMessage (r.ok ? juce::String ("Scattered, and every OCR Audio plugin, is now unlocked forever on this computer.") : r.message)
            .withButton ("OK").withAssociatedComponent (safeThis.getComponent()), nullptr);
        safeThis->repaint();
    });
}

//==============================================================================
ScatteredAudioProcessorEditor::ScatteredAudioProcessorEditor (ScatteredAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (LayoutStore::kWidth / 2, LayoutStore::kHeight / 2, LayoutStore::kWidth * 2, LayoutStore::kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) LayoutStore::kWidth / LayoutStore::kHeight);
    setSize (1120, 700);
}

void ScatteredAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) LayoutStore::kWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.setBounds (0, 0, LayoutStore::kWidth, LayoutStore::kHeight);
}
