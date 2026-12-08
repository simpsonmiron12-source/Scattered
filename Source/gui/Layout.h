#pragma once
// Scattered - layout system used by every page, and by DEV MODE (the in-plugin GUI builder).
//
// Every control on every page has an id ("page/control") and a default rectangle in code.
// LayoutStore holds overrides: first the ones baked into the plugin (Source/gui/Layout.json, compiled in),
// then, in developer builds, the ones you last saved in dev mode. Dev mode edits the store live.

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

class LayoutStore
{
public:
    static constexpr int kWidth = 1280, kHeight = 800;

    bool has (const juce::String& id) const { return rects.count (id) > 0; }
    juce::Rectangle<int> get (const juce::String& id, juce::Rectangle<int> fallback) const
    {
        auto it = rects.find (id);
        return it == rects.end() ? fallback : it->second;
    }
    void set (const juce::String& id, juce::Rectangle<int> r) { rects[id] = r; }
    void remove (const juce::String& id)                       { rects.erase (id); }
    void removePrefix (const juce::String& prefix)
    {
        for (auto it = rects.begin(); it != rects.end();) it = it->first.startsWith (prefix) ? rects.erase (it) : std::next (it);
    }
    void clear() { rects.clear(); }
    int size() const { return (int) rects.size(); }

    bool loadJson (const juce::String& json)
    {
        auto v = juce::JSON::parse (json);
        auto* items = v.getProperty ("items", {}).getDynamicObject();
        if (items == nullptr) return false;
        for (auto& p : items->getProperties())
        {
            auto* arr = p.value.getArray();
            if (arr != nullptr && arr->size() == 4)
                rects[p.name.toString()] = { (int) (*arr)[0], (int) (*arr)[1], (int) (*arr)[2], (int) (*arr)[3] };
        }
        return true;
    }

    juce::String toJson() const
    {
        // Written by hand so the file is sorted and diff-friendly: one control per line.
        juce::String s ("{\n  \"version\": 1,\n  \"canvas\": [" + juce::String (kWidth) + ", " + juce::String (kHeight) + "],\n  \"items\": {");
        bool first = true;
        for (auto& [id, r] : rects)
        {
            s << (first ? "\n" : ",\n") << "    \"" << id << "\": [" << r.getX() << ", " << r.getY() << ", " << r.getWidth() << ", " << r.getHeight() << "]";
            first = false;
        }
        s << (rects.empty() ? "}\n}\n" : "\n  }\n}\n");
        return s;
    }

    // Where dev-mode layouts are saved. In a dev build with the source folder known, straight into the project
    // so the next build bakes it in; otherwise into AppData.
    static juce::File sourceLayoutFile()
    {
       #ifdef SCATTERED_SOURCE_DIR
        juce::File f (juce::String (SCATTERED_SOURCE_DIR) + "/Source/gui/Layout.json");
        if (f.getParentDirectory().isDirectory()) return f;
       #endif
        return {};
    }
    static juce::File userLayoutFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("OCR Audio").getChildFile ("Scattered").getChildFile ("DevLayout.json");
    }

private:
    std::map<juce::String, juce::Rectangle<int>> rects;
};

// A page: a component whose children are placed from the LayoutStore.
class Page : public juce::Component
{
public:
    struct Item
    {
        juce::String id;                // without the page prefix
        juce::Component* comp = nullptr;
        juce::Rectangle<int> def;
        bool isPanel = false;
    };

    Page (const juce::String& pageId, LayoutStore& store) : id (pageId), layout (store) { setInterceptsMouseClicks (false, true); }

    const juce::String& getPageId() const    { return id; }
    std::vector<Item>& getItems()            { return items; }
    juce::String fullId (const Item& it) const { return id + "/" + it.id; }

    juce::Rectangle<int> boundsFor (const Item& it) const { return layout.get (fullId (it), it.def); }

    void resized() override
    {
        for (auto& it : items) if (it.comp != nullptr) it.comp->setBounds (boundsFor (it));
    }

    // Adds and owns a component.
    template <typename C>
    C& place (const juce::String& itemId, std::unique_ptr<C> c, juce::Rectangle<int> def, bool panel = false)
    {
        auto* raw = c.get();
        addAndMakeVisible (*raw);
        if (panel) raw->toBack();
        items.push_back ({ itemId, raw, def, panel });
        owned.push_back (std::move (c));
        return *raw;
    }
    // Adds a component owned elsewhere.
    void placeExternal (const juce::String& itemId, juce::Component& c, juce::Rectangle<int> def)
    {
        addAndMakeVisible (c);
        items.push_back ({ itemId, &c, def, false });
    }

protected:
    juce::String id;
    LayoutStore& layout;
    std::vector<Item> items;
    std::vector<std::unique_ptr<juce::Component>> owned;
};
