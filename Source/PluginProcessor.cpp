#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sc;

//==============================================================================
juce::String ScatteredAudioProcessor::formatValue (const ParamDef& d, float v)
{
    switch (d.kind)
    {
        case Kind::Choice: return juce::String (d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, (int) std::round (v))]);
        case Kind::Bool:   return v >= 0.5f ? "On" : "Off";
        default: break;
    }
    const juce::String u (d.unit);
    if (u == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (v, v < 10.0f ? 2 : (v < 100.0f ? 1 : 0)) + " Hz";
    if (u == "ms") return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (v, v < 10.0f ? 1 : 0) + " ms";
    if (u == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (u == "st") return (v > 0 ? "+" : "") + juce::String ((int) std::round (v)) + " steps";
    if (u == "x")  return juce::String (v, 2) + "x";
    if (d.kind == Kind::Int) return juce::String ((int) std::round (v));
    if (d.min == 0.0f && d.max == 1.0f)  return juce::String (juce::roundToInt (v * 100.0f)) + "%";
    if (d.min == -1.0f && d.max == 1.0f) return (v > 0.005f ? "+" : "") + juce::String (juce::roundToInt (v * 100.0f)) + "%";
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout ScatteredAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : ParamTable::get().all())
    {
        const juce::ParameterID pid { juce::String (d.id), 1 };
        const juce::String name (d.name);
        switch (d.kind)
        {
            case Kind::Float:
            {
                auto attr = juce::AudioParameterFloatAttributes().withLabel (juce::String (d.unit))
                                .withStringFromValueFunction ([&d] (float v, int) { return formatValue (d, v); });
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, name, juce::NormalisableRange<float> (d.min, d.max, 0.0f, d.skew), d.def, attr));
                break;
            }
            case Kind::Int:
            {
                auto attr = juce::AudioParameterIntAttributes().withLabel (juce::String (d.unit))
                                .withStringFromValueFunction ([&d] (int v, int) { return formatValue (d, (float) v); });
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, name, (int) d.min, (int) d.max, (int) d.def, attr));
                break;
            }
            case Kind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, name, d.def >= 0.5f));
                break;
            case Kind::Choice:
            {
                juce::StringArray items; for (auto& c : d.choices) items.add (juce::String (c));
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, name, items, (int) d.def));
                break;
            }
        }
    }
    return layout;
}

ocr::LicenseConfig ScatteredAudioProcessor::makeLicenseConfig()
{
    ocr::LicenseConfig c;
    c.productId   = "scattered";
    c.productName = "Scattered";
    c.trialDays   = 30;
    return c;
}

//==============================================================================
ScatteredAudioProcessor::ScatteredAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "Scattered", createParameterLayout())
{
    const auto& T = ParamTable::get();
    raw.reserve ((size_t) T.size());
    for (const auto& d : T.all()) raw.push_back (apvts.getRawParameterValue (juce::String (d.id)));

    envShapes = { EnvShape::preset (0), EnvShape::preset (1), EnvShape::preset (0), EnvShape::preset (1) };
    for (int i = 0; i < 4; ++i) { engine.envShapes[i].write (envShapes[(size_t) i]); engine.patterns[i].write (patterns[(size_t) i]); }
    engine.matrix.write (mods);
}

bool ScatteredAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    if (in != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void ScatteredAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, juce::jmax (32, samplesPerBlock));
    monoScratch.setSize (1, juce::jmax (32, samplesPerBlock));
    licenseGain = license.shouldSilence() ? 0.0f : 1.0f;
}

void ScatteredAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;

    auto mainOut = getBusBuffer (buffer, false, 0);
    const int numCh = mainOut.getNumChannels();
    if (numCh == 0) return;

    for (size_t i = 0; i < raw.size(); ++i) engine.setBase ((int) i, raw[i]->load());

    sc::Transport t;
    t.sampleRate = getSampleRate();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) t.ppq = *ppq;
            t.playing = pos->getIsPlaying();
        }

    const float* scL = nullptr; const float* scR = nullptr;
    if (getBusCount (true) > 1)
        if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        {
            auto sc = getBusBuffer (buffer, true, 1);
            if (sc.getNumChannels() > 0) { scL = sc.getReadPointer (0); scR = sc.getReadPointer (sc.getNumChannels() > 1 ? 1 : 0); }
        }

    float* L = mainOut.getWritePointer (0);
    float* R = nullptr;
    if (numCh > 1) R = mainOut.getWritePointer (1);
    else
    {
        if (monoScratch.getNumSamples() < n) monoScratch.setSize (1, n, false, false, true);
        R = monoScratch.getWritePointer (0);
        std::copy (L, L + n, R);
    }

    engine.process (L, R, n, scL, scR, t);

    if (numCh == 1) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);

    // Trial over and not activated: fade to silence (20 ms) and stay silent until a license is entered.
    const float target = license.shouldSilence() ? 0.0f : 1.0f;
    if (target < 0.5f || licenseGain < 1.0f)
    {
        const float step = 1.0f / (0.02f * (float) getSampleRate());
        for (int i = 0; i < n; ++i)
        {
            licenseGain = target > licenseGain ? juce::jmin (target, licenseGain + step) : juce::jmax (target, licenseGain - step);
            for (int ch = 0; ch < numCh; ++ch) mainOut.setSample (ch, i, mainOut.getSample (ch, i) * licenseGain);
        }
    }
}

//==============================================================================
void ScatteredAudioProcessor::setEnvShape (int i, const EnvShape& s)
{
    envShapes[(size_t) i] = s; envShapes[(size_t) i].sort();
    engine.envShapes[i].write (envShapes[(size_t) i]);
}

void ScatteredAudioProcessor::setPattern (int i, const StepPattern& p)
{
    patterns[(size_t) i] = p;
    engine.patterns[i].write (p);
}

void ScatteredAudioProcessor::setMods (const ModMatrix& m)
{
    mods = m;
    engine.matrix.write (mods);
    ++modVersion;
}

juce::ValueTree ScatteredAudioProcessor::saveExtraState() const
{
    juce::ValueTree extra ("Extra");
    for (int e = 0; e < 4; ++e)
    {
        juce::StringArray pts;
        const auto& s = envShapes[(size_t) e];
        for (int k = 0; k < s.n; ++k) pts.add (juce::String (s.p[(size_t) k].x, 4) + "," + juce::String (s.p[(size_t) k].y, 4) + "," + juce::String (s.p[(size_t) k].curve, 3));
        juce::ValueTree env ("Env"); env.setProperty ("i", e, nullptr); env.setProperty ("points", pts.joinIntoString (";"), nullptr);
        extra.appendChild (env, nullptr);
    }
    for (int r = 0; r < 4; ++r)
    {
        juce::StringArray v; for (float x : patterns[(size_t) r].v) v.add (juce::String (x, 3));
        juce::ValueTree st ("Steps"); st.setProperty ("i", r, nullptr); st.setProperty ("values", v.joinIntoString (","), nullptr);
        extra.appendChild (st, nullptr);
    }
    const auto& T = ParamTable::get();
    for (int k = 0; k < mods.n; ++k)
    {
        const auto& m = mods.e[(size_t) k];
        if (m.target < 0 || m.target >= T.size()) continue;
        juce::ValueTree mt ("Mod");
        mt.setProperty ("section", m.section, nullptr); mt.setProperty ("source", m.source, nullptr);
        mt.setProperty ("target", juce::String (T[m.target].id), nullptr); mt.setProperty ("depth", m.depth, nullptr);
        mt.setProperty ("bipolar", m.bipolar, nullptr);
        mt.setProperty ("offset", m.offset, nullptr);
        extra.appendChild (mt, nullptr);
    }
    return extra;
}

void ScatteredAudioProcessor::loadExtraState (const juce::ValueTree& extra)
{
    if (! extra.isValid()) return;
    ModMatrix m;
    for (const auto& child : extra)
    {
        if (child.hasType ("Env"))
        {
            const int e = juce::jlimit (0, 3, (int) child.getProperty ("i"));
            EnvShape s;
            for (auto& tok : juce::StringArray::fromTokens (child.getProperty ("points").toString(), ";", ""))
            {
                auto parts = juce::StringArray::fromTokens (tok, ",", "");
                if (parts.size() >= 2) s.add (parts[0].getFloatValue(), parts[1].getFloatValue(), parts.size() > 2 ? parts[2].getFloatValue() : 0.0f);
            }
            if (s.n >= 2) setEnvShape (e, s);
        }
        else if (child.hasType ("Steps"))
        {
            const int r = juce::jlimit (0, 3, (int) child.getProperty ("i"));
            StepPattern p;
            auto vals = juce::StringArray::fromTokens (child.getProperty ("values").toString(), ",", "");
            for (int k = 0; k < juce::jmin (32, vals.size()); ++k) p.v[(size_t) k] = juce::jlimit (0.0f, 1.0f, vals[k].getFloatValue());
            setPattern (r, p);
        }
        else if (child.hasType ("Mod"))
        {
            const auto id = child.getProperty ("target").toString().toStdString();
            if (! ParamTable::get().has (id)) continue;
            ModEntry e;
            e.section = (int) child.getProperty ("section"); e.source = (int) child.getProperty ("source");
            e.target = pidx (id); e.depth = (float) child.getProperty ("depth"); e.bipolar = (bool) child.getProperty ("bipolar");
            e.offset = (float) child.getProperty ("offset", 0.0f);
            m.add (e);
        }
    }
    setMods (m);
}

void ScatteredAudioProcessor::resetToDefaults()
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (int e = 0; e < 4; ++e) setEnvShape (e, EnvShape::preset (e % 2 == 0 ? 0 : 1));
    for (int r = 0; r < 4; ++r) setPattern (r, StepPattern());
    setMods (ModMatrix());
}

void ScatteredAudioProcessor::setCurrentProgram (int index)
{
    currentProgram = juce::jlimit (0, juce::jmax (0, presets.getNumFactory() - 1), index);
    presets.loadFactory (currentProgram);
}

void ScatteredAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    auto old = state.getChildWithName ("Extra");
    if (old.isValid()) state.removeChild (old, nullptr);
    state.appendChild (saveExtraState(), nullptr);
    state.setProperty ("preset", presets.currentName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ScatteredAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType())) return;
        auto extra = tree.getChildWithName ("Extra").createCopy();
        presets.currentName = tree.getProperty ("preset", "Init").toString();
        apvts.replaceState (tree);
        loadExtraState (extra);
    }
}

juce::AudioProcessorEditor* ScatteredAudioProcessor::createEditor() { return new ScatteredAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ScatteredAudioProcessor(); }
