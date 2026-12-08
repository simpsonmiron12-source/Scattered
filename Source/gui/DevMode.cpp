#include "DevMode.h"

//==============================================================================
void DevOverlay::paint (juce::Graphics& g)
{
    if (showGrid)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int x = 0; x < getWidth(); x += 20) g.drawVerticalLine (x, 0.0f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 20) g.drawHorizontalLine (y, 0.0f, (float) getWidth());
    }
    if (! getPages) return;
    for (auto* p : getPages())
        for (auto& it : p->getItems())
        {
            if (it.comp == nullptr || ! it.comp->isVisible()) continue;
            auto r = toOverlay (p, p->boundsFor (it));
            g.setColour ((it.isPanel ? juce::Colour (0xffffd166) : theme::pulsar).withAlpha (layout.has (p->fullId (it)) ? 0.55f : 0.25f));
            g.drawRect (r, 1);
        }
    if (selPage != nullptr && selItem >= 0)
    {
        auto r = toOverlay (selPage, selectedBounds());
        g.setColour (juce::Colours::white);
        g.drawRect (r, 2);
        g.fillRect (r.getRight() - 9, r.getBottom() - 9, 9, 9);
        auto tag = juce::Rectangle<int> (r.getX(), r.getY() - 18, 320, 18);
        if (tag.getY() < 0) tag.setY (r.getBottom() + 2);
        g.setColour (juce::Colour (0xe0000000)); g.fillRect (tag);
        g.setColour (juce::Colours::white); g.setFont (theme::font (12.0f, true));
        auto b = selectedBounds();
        g.drawText (selectedId() + "   " + juce::String (b.getX()) + ", " + juce::String (b.getY()) + "   " + juce::String (b.getWidth()) + " x " + juce::String (b.getHeight()),
                    tag.reduced (4, 0), juce::Justification::centredLeft);
    }
}

juce::Rectangle<int> DevOverlay::selectedBounds() const
{
    if (selPage == nullptr || selItem < 0) return {};
    return selPage->boundsFor (selPage->getItems()[(size_t) selItem]);
}

void DevOverlay::setSelectedBounds (juce::Rectangle<int> r, bool recordUndo)
{
    if (selPage == nullptr || selItem < 0) return;
    const auto id = selectedId();
    if (recordUndo) undoStack.push_back ({ id, layout.has (id), selectedBounds(), selPage });
    r.setWidth (juce::jmax (8, r.getWidth())); r.setHeight (juce::jmax (8, r.getHeight()));
    layout.set (id, r);
    selPage->resized();
    notify();
}

void DevOverlay::resetSelected()
{
    if (selPage == nullptr || selItem < 0) return;
    const auto id = selectedId();
    undoStack.push_back ({ id, layout.has (id), selectedBounds(), selPage });
    layout.remove (id);
    selPage->resized();
    notify();
}

void DevOverlay::resetPage()
{
    if (! getPages) return;
    auto pages = getPages();
    if (pages.empty()) return;
    auto* p = pages.back();
    layout.removePrefix (p->getPageId() + "/");
    undoStack.clear();
    p->resized();
    notify();
}

void DevOverlay::undo()
{
    if (undoStack.empty()) return;
    auto u = undoStack.back(); undoStack.pop_back();
    if (u.had) layout.set (u.id, u.r); else layout.remove (u.id);
    if (u.page != nullptr) u.page->resized();
    notify();
}

void DevOverlay::notify()
{
    repaint();
    if (onSelect) onSelect (selectedId());
}

void DevOverlay::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (selPage != nullptr && selItem >= 0)
    {
        auto r = toOverlay (selPage, selectedBounds());
        if (juce::Rectangle<int> (r.getRight() - 12, r.getBottom() - 12, 14, 14).contains (e.getPosition()))
        {
            resizing = true; dragStart = selectedBounds();
            undoStack.push_back ({ selectedId(), layout.has (selectedId()), dragStart, selPage });
            return;
        }
    }
    resizing = false;
    selPage = nullptr; selItem = -1;
    if (getPages)
    {
        auto pages = getPages();
        // topmost first: last page, last item; controls before panels
        for (int pass = 0; pass < 2 && selItem < 0; ++pass)
            for (auto pit = pages.rbegin(); pit != pages.rend() && selItem < 0; ++pit)
            {
                auto& items = (*pit)->getItems();
                for (int i = (int) items.size() - 1; i >= 0; --i)
                {
                    const auto& it = items[(size_t) i];
                    if (it.comp == nullptr || ! it.comp->isVisible() || it.isPanel != (pass == 1)) continue;
                    if (toOverlay (*pit, (*pit)->boundsFor (it)).contains (e.getPosition())) { selPage = *pit; selItem = i; break; }
                }
            }
    }
    if (selItem >= 0)
    {
        dragStart = selectedBounds();
        undoStack.push_back ({ selectedId(), layout.has (selectedId()), dragStart, selPage });
    }
    notify();
}

void DevOverlay::mouseDrag (const juce::MouseEvent& e)
{
    if (selPage == nullptr || selItem < 0) return;
    const auto d = e.getOffsetFromDragStart();
    auto r = dragStart;
    if (resizing) r.setSize (snapTo (dragStart.getWidth() + d.x), snapTo (dragStart.getHeight() + d.y));
    else          r.setPosition (snapTo (dragStart.getX() + d.x), snapTo (dragStart.getY() + d.y));
    setSelectedBounds (r, false);
}

void DevOverlay::mouseUp (const juce::MouseEvent&)
{
    resizing = false;
    // drop the undo entry if nothing actually changed
    if (! undoStack.empty() && selPage != nullptr && undoStack.back().id == selectedId() && undoStack.back().r == selectedBounds() && undoStack.back().had == layout.has (selectedId()))
        undoStack.pop_back();
}

bool DevOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { undo(); return true; }
    if (selPage == nullptr || selItem < 0) return false;
    const int step = k.getModifiers().isShiftDown() ? 10 : 1;
    int dx = 0, dy = 0;
    if (k.getKeyCode() == juce::KeyPress::leftKey) dx = -step;
    else if (k.getKeyCode() == juce::KeyPress::rightKey) dx = step;
    else if (k.getKeyCode() == juce::KeyPress::upKey) dy = -step;
    else if (k.getKeyCode() == juce::KeyPress::downKey) dy = step;
    else if (k.getKeyCode() == juce::KeyPress::escapeKey) { clearSelection(); notify(); return true; }
    else return false;
    auto r = selectedBounds();
    if (k.getModifiers().isAltDown()) r.setSize (r.getWidth() + dx, r.getHeight() + dy);
    else r.translate (dx, dy);
    setSelectedBounds (r);
    return true;
}

//==============================================================================
DevToolbar::DevToolbar (DevOverlay& o, LayoutStore& s) : overlay (o), layout (s)
{
    info.setFont (theme::font (13.0f, true));
    info.setColour (juce::Label::textColourId, theme::text);
    status.setFont (theme::font (12.0f));
    status.setColour (juce::Label::textColourId, theme::good);
    addAndMakeVisible (info); addAndMakeVisible (status);
    for (auto* t : { &ex, &ey, &ew, &eh })
    {
        t->setInputRestrictions (5, "-0123456789");
        t->setJustification (juce::Justification::centred);
        t->onReturnKey = [this] { applyEdits(); };
        t->onFocusLost = [this] { applyEdits(); };
        addAndMakeVisible (*t);
    }
    undoBtn.onClick   = [this] { overlay.undo(); };
    resetItem.onClick = [this] { overlay.resetSelected(); };
    resetPage.onClick = [this] { overlay.resetPage(); };
    snapBtn.onClick   = [this]
    {
        overlay.snap = overlay.snap == 1 ? 4 : overlay.snap == 4 ? 10 : 1;
        snapBtn.setButtonText ("Snap " + juce::String (overlay.snap));
    };
    gridBtn.setClickingTogglesState (true); gridBtn.setToggleState (true, juce::dontSendNotification);
    gridBtn.setColour (juce::TextButton::buttonOnColourId, theme::pulsar);
    gridBtn.onClick   = [this] { overlay.showGrid = gridBtn.getToggleState(); overlay.repaint(); };
    copyBtn.onClick   = [this] { juce::SystemClipboard::copyTextToClipboard (layout.toJson()); status.setText ("Layout JSON copied to the clipboard", juce::dontSendNotification); };
    saveBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a2a7a));
    saveBtn.onClick   = [this] { save(); };
    exitBtn.onClick   = [this] { if (onExit) onExit(); };
    for (auto* b : { &undoBtn, &resetItem, &resetPage, &snapBtn, &gridBtn, &copyBtn, &saveBtn, &exitBtn }) addAndMakeVisible (*b);
    showSelection ({});
}

void DevToolbar::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xf0080a1e));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.setColour (theme::pulsar);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
}

void DevToolbar::resized()
{
    auto r = getLocalBounds().reduced (6, 5);
    auto top = r.removeFromTop (24);
    exitBtn.setBounds (top.removeFromRight (80)); top.removeFromRight (6);
    saveBtn.setBounds (top.removeFromRight (70)); top.removeFromRight (6);
    copyBtn.setBounds (top.removeFromRight (90)); top.removeFromRight (6);
    gridBtn.setBounds (top.removeFromRight (56)); top.removeFromRight (6);
    snapBtn.setBounds (top.removeFromRight (70)); top.removeFromRight (6);
    resetPage.setBounds (top.removeFromRight (90)); top.removeFromRight (6);
    resetItem.setBounds (top.removeFromRight (90)); top.removeFromRight (6);
    undoBtn.setBounds (top.removeFromRight (60)); top.removeFromRight (10);
    for (auto* t : { &eh, &ew, &ey, &ex }) { t->setBounds (top.removeFromRight (52)); top.removeFromRight (4); }
    info.setBounds (top);
    r.removeFromTop (3);
    status.setBounds (r);
}

void DevToolbar::showSelection (const juce::String& id)
{
    const auto b = overlay.selectedBounds();
    info.setText (id.isEmpty() ? juce::String ("DEV MODE  -  click any control") : "DEV  " + id, juce::dontSendNotification);
    const bool has = id.isNotEmpty();
    for (auto* t : { &ex, &ey, &ew, &eh }) t->setEnabled (has);
    if (has && ! (ex.hasKeyboardFocus (false) || ey.hasKeyboardFocus (false) || ew.hasKeyboardFocus (false) || eh.hasKeyboardFocus (false)))
    {
        ex.setText (juce::String (b.getX()), false); ey.setText (juce::String (b.getY()), false);
        ew.setText (juce::String (b.getWidth()), false); eh.setText (juce::String (b.getHeight()), false);
    }
    if (onLayoutChanged) onLayoutChanged();
}

void DevToolbar::applyEdits()
{
    if (overlay.selectedId().isEmpty()) return;
    juce::Rectangle<int> r (ex.getText().getIntValue(), ey.getText().getIntValue(), ew.getText().getIntValue(), eh.getText().getIntValue());
    if (r != overlay.selectedBounds()) overlay.setSelectedBounds (r);
}

void DevToolbar::save()
{
    const auto json = layout.toJson();
    juce::StringArray where;
    auto user = LayoutStore::userLayoutFile();
    user.getParentDirectory().createDirectory();
    if (user.replaceWithText (json)) where.add ("AppData");
    auto src = LayoutStore::sourceLayoutFile();
    if (src != juce::File() && src.replaceWithText (json)) where.add ("Source/gui/Layout.json (rebuild to bake it in)");
    status.setColour (juce::Label::textColourId, where.isEmpty() ? theme::danger : theme::good);
    status.setText (where.isEmpty() ? juce::String ("Couldn't save. Use Copy JSON and paste it into Source/gui/Layout.json")
                                    : "Saved " + juce::String (layout.size()) + " positions to " + where.joinIntoString (" + "), juce::dontSendNotification);
}
