#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class ScatteredAudioProcessor;

// Factory presets (built into the plugin) and user presets (.scattered files in
// <AppData>/OCR Audio/Scattered/Presets). A preset holds every parameter, the four envelope shapes,
// the four step patterns and the modulation assignments.
class PresetManager
{
public:
    explicit PresetManager (ScatteredAudioProcessor& p) : proc (p) {}

    int getNumFactory() const;
    juce::String getFactoryName (int i) const;
    void loadFactory (int i);

    juce::StringArray getUserNames() const;
    bool saveUser (const juce::String& name);
    bool loadUser (const juce::String& name);
    bool deleteUser (const juce::String& name);
    static juce::File userFolder();

    // Browser: categories, tags and favourites (favourites are kept in <AppData>/OCR Audio/Scattered/Favourites.txt)
    static const juce::StringArray& categories();
    juce::String getFactoryCategory (int i) const;
    juce::String getFactoryTags (int i) const;
    bool isFavourite (const juce::String& name) const;
    void toggleFavourite (const juce::String& name);

    juce::String currentName { "Init" };

private:
    ScatteredAudioProcessor& proc;
    mutable juce::StringArray favourites;
    mutable bool favouritesLoaded = false;
};
