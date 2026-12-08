#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ScatteredEngine.h"
#include "ocr_licensing/OCRLicensing.h"
#include "PresetManager.h"

// Scattered by OCR Audio: Nebula (grains) + Corona (3-stage heat) + Pulsar (rhythm) in one plugin.
class ScatteredAudioProcessor : public juce::AudioProcessor
{
public:
    ScatteredAudioProcessor();
    ~ScatteredAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                    { return true; }

    const juce::String getName() const override        { return "Scattered"; }
    bool acceptsMidi() const override                  { return false; }
    bool producesMidi() const override                 { return false; }
    bool isMidiEffect() const override                 { return false; }
    double getTailLengthSeconds() const override       { return 10.0; }

    int getNumPrograms() override                      { return juce::jmax (1, presets.getNumFactory()); }
    int getCurrentProgram() override                   { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override { return presets.getFactoryName (index); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ----- shapes and modulation edited by the GUI (message thread)
    const sc::EnvShape& getEnvShape (int i) const      { return envShapes[(size_t) i]; }
    void setEnvShape (int i, const sc::EnvShape& s);
    const sc::StepPattern& getPattern (int i) const    { return patterns[(size_t) i]; }
    void setPattern (int i, const sc::StepPattern& p);
    const sc::ModMatrix& getMods() const               { return mods; }
    void setMods (const sc::ModMatrix& m);
    int modsVersion() const                            { return modVersion; }

    // GUI only: the editor listens here so the readout pane can show whatever control you're touching.
    std::function<void (const juce::String& name, const juce::String& value)> readoutSink;
    void postReadout (const juce::String& name, const juce::String& value) { if (readoutSink) readoutSink (name, value); }

    // whole-state helpers used by presets
    juce::ValueTree saveExtraState() const;
    void loadExtraState (const juce::ValueTree& extra);
    void resetToDefaults();

    juce::AudioProcessorValueTreeState apvts;
    sc::ScatteredEngine engine;
    ocr::LicenseClient license { makeLicenseConfig() };
    PresetManager presets { *this };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static juce::String formatValue (const sc::ParamDef& d, float v);

private:
    static ocr::LicenseConfig makeLicenseConfig();

    std::vector<std::atomic<float>*> raw;
    std::array<sc::EnvShape, 4> envShapes;
    std::array<sc::StepPattern, 4> patterns;
    sc::ModMatrix mods;
    int modVersion = 0, currentProgram = 0;
    float licenseGain = 1.0f;
    juce::AudioBuffer<float> monoScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScatteredAudioProcessor)
};
