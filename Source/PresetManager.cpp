#include "PresetManager.h"
#include "PluginProcessor.h"

using namespace sc;

#include "dsp/FactoryPresets.h"

namespace
{
using presets::PresetData;
juce::File favouritesFile() { return PresetManager::userFolder().getParentDirectory().getChildFile ("Favourites.txt"); }
} // namespace

const juce::StringArray& PresetManager::categories()
{
    static const juce::StringArray c { "All", "Favourites", "Ambient", "Grains", "Heat", "Bass", "Drums", "Vocals", "Rhythm", "Glitch", "Lo-fi", "Hybrid", "Templates", "User" };
    return c;
}
juce::String PresetManager::getFactoryCategory (int i) const { return i >= 0 && i < getNumFactory() ? juce::String (presets::all()[(size_t) i].category) : juce::String(); }
juce::String PresetManager::getFactoryTags (int i) const     { return i >= 0 && i < getNumFactory() ? juce::String (presets::all()[(size_t) i].tags) : juce::String(); }

bool PresetManager::isFavourite (const juce::String& name) const
{
    if (! favouritesLoaded) { favourites.addLines (favouritesFile().loadFileAsString()); favourites.removeEmptyStrings(); favouritesLoaded = true; }
    return favourites.contains (name);
}
void PresetManager::toggleFavourite (const juce::String& name)
{
    if (isFavourite (name)) favourites.removeString (name); else favourites.add (name);
    favouritesFile().replaceWithText (favourites.joinIntoString ("\n"));
}

int PresetManager::getNumFactory() const                    { return (int) presets::all().size(); }
juce::String PresetManager::getFactoryName (int i) const    { return i >= 0 && i < getNumFactory() ? juce::String (presets::all()[(size_t) i].name) : juce::String(); }

void PresetManager::loadFactory (int i)
{
    if (i < 0 || i >= getNumFactory()) return;
    const auto& f = presets::all()[(size_t) i];
    proc.resetToDefaults();
    for (const auto& [id, v] : f.values)
        if (auto* p = proc.apvts.getParameter (juce::String (id)))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    for (const auto& [e, shape] : f.envPresets) proc.setEnvShape (e, EnvShape::preset (shape));
    for (const auto& [r, vals] : f.steps)
    {
        StepPattern p; p.v.fill (0.0f);
        for (size_t k = 0; k < vals.size() && k < 32; ++k) p.v[k] = vals[k];
        for (size_t k = vals.size(); k < 32 && ! vals.empty(); ++k) p.v[k] = vals[k % vals.size()];
        proc.setPattern (r, p);
    }
    ModMatrix m;
    for (const auto& s : f.mods)
    {
        if (! ParamTable::get().has (s.target) || std::abs (s.depth) < 1.0e-4f) continue;
        ModEntry e; e.section = s.section; e.source = s.source; e.target = pidx (s.target); e.depth = juce::jlimit (-1.0f, 1.0f, s.depth); e.bipolar = s.bipolar;
        m.add (e);
    }
    proc.setMods (m);
    currentName = juce::String (f.name);
}

juce::File PresetManager::userFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OCR Audio").getChildFile ("Scattered").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

juce::StringArray PresetManager::getUserNames() const
{
    juce::StringArray names;
    for (auto& f : userFolder().findChildFiles (juce::File::findFiles, false, "*.scattered")) names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

bool PresetManager::saveUser (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto state = proc.apvts.copyState();
    auto old = state.getChildWithName ("Extra");
    if (old.isValid()) state.removeChild (old, nullptr);
    state.appendChild (proc.saveExtraState(), nullptr);
    auto xml = state.createXml();
    if (xml == nullptr) return false;
    const bool ok = xml->writeTo (userFolder().getChildFile (clean + ".scattered"));
    if (ok) currentName = clean;
    return ok;
}

bool PresetManager::loadUser (const juce::String& name)
{
    auto file = userFolder().getChildFile (name + ".scattered");
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (proc.apvts.state.getType())) return false;
    auto extra = tree.getChildWithName ("Extra").createCopy();
    proc.resetToDefaults();
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto child = tree.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid()) rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child.getProperty ("value")));
        }
    proc.loadExtraState (extra);
    currentName = name;
    return true;
}

bool PresetManager::deleteUser (const juce::String& name)
{
    return userFolder().getChildFile (name + ".scattered").deleteFile();
}
