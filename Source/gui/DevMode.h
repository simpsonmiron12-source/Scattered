#pragma once
// Scattered - DEV MODE: the GUI builder that lives inside the plugin.
//
// Turn it on with the DEV button (developer builds) or Ctrl+Shift+D. Then:
//   click        select a control (or panel)          drag          move it (snaps to the grid)
//   drag corner  resize                               arrow keys    nudge 1 px (Shift = 10 px, Alt = resize)
//   Ctrl+Z       undo                                 X/Y/W/H boxes type exact numbers
//   SAVE         writes Source/gui/Layout.json (baked into the next build) + a copy in AppData
// Nothing in dev mode changes the sound.

#include "Layout.h"
#include "Theme.h"

class DevOverlay : public juce::Component
{
public:
    DevOverlay (LayoutStore& store) : layout (store) { setWantsKeyboardFocus (true); }

    std::function<std::vector<Page*>()> getPages;          // pages currently editable (header + visible page)
    std::function<void (const juce::String&)> onSelect;    // tells the toolbar what is selected

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    juce::String selectedId() const { return selPage != nullptr && selItem >= 0 ? selPage->fullId (selPage->getItems()[(size_t) selItem]) : juce::String(); }
    juce::Rectangle<int> selectedBounds() const;
    void setSelectedBounds (juce::Rectangle<int> r, bool recordUndo = true);
    void resetSelected();
    void resetPage();
    void undo();
    void clearSelection() { selPage = nullptr; selItem = -1; repaint(); }
    int snap = 4;
    bool showGrid = true;

private:
    struct Undo { juce::String id; bool had; juce::Rectangle<int> r; Page* page; };
    juce::Rectangle<int> toOverlay (Page* p, juce::Rectangle<int> r) const { return r + getLocalPoint (p, juce::Point<int>()); }
    void notify();
    int snapTo (int v) const { return snap <= 1 ? v : juce::roundToInt ((float) v / (float) snap) * snap; }

    LayoutStore& layout;
    Page* selPage = nullptr;
    int selItem = -1;
    bool resizing = false;
    juce::Rectangle<int> dragStart;
    std::vector<Undo> undoStack;
};

class DevToolbar : public juce::Component
{
public:
    DevToolbar (DevOverlay&, LayoutStore&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showSelection (const juce::String& id);
    std::function<void()> onExit;
    std::function<void()> onLayoutChanged;

private:
    void applyEdits();
    void save();
    DevOverlay& overlay;
    LayoutStore& layout;
    juce::Label info, status;
    juce::TextEditor ex, ey, ew, eh;
    juce::TextButton undoBtn { "Undo" }, resetItem { "Reset item" }, resetPage { "Reset page" }, snapBtn { "Snap 4" },
                     gridBtn { "Grid" }, copyBtn { "Copy JSON" }, saveBtn { "SAVE" }, exitBtn { "Exit DEV" };
};
