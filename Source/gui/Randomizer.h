#pragma once
// Scattered - "dice": randomises one section inside musical, safe ranges.
// Levels, section dry/wet, macros and envelope rates are left alone so a roll never jumps in volume or loses your mix.

#include "../PluginProcessor.h"

namespace randomizer
{
inline bool skip (const std::string& id)
{
    static const char* keep[] { ".in", ".out", ".mix", "macro", ".level", ".vol", "p.xy", ".env", ".on", ".mute", ".solo", ".sync" };
    if (id == "n.gMix") return false;                 // the granulator blend is part of the sound, so it may move
    for (auto* k : keep) if (id.find (k) != std::string::npos) return true;
    return false;
}

// Upper limits (normalised) for controls that can get loud or wild.
inline float ceiling (const std::string& id)
{
    if (id.find ("drive") != std::string::npos) return 0.65f;
    if (id.find (".fb") != std::string::npos && id.find ("Hp") == std::string::npos && id.find ("Lp") == std::string::npos) return 0.6f;
    if (id.find ("gain") != std::string::npos) return 0.5f;
    if (id == "n.count") return 0.5f;
    return 1.0f;
}

inline void set (ScatteredAudioProcessor& p, const std::string& id, float norm)
{
    if (auto* prm = p.apvts.getParameter (juce::String (id)))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm)); prm->endChangeGesture();
    }
}

inline void section (ScatteredAudioProcessor& p, sc::Section s)
{
    juce::Random rng;
    const auto& T = sc::ParamTable::get();
    for (int i = 0; i < T.size(); ++i)
    {
        const auto& d = T[i];
        if (d.section != s || skip (d.id)) continue;
        // FX slot knobs follow whatever module is in the slot, so they're rolled freely; module types change less often.
        if (d.id.size() > 5 && d.id.substr (d.id.size() - 5) == ".type" && d.id.find (".fx") != std::string::npos)
        {
            if (rng.nextFloat() < 0.35f) set (p, d.id, rng.nextFloat());
            continue;
        }
        if (d.kind == sc::Kind::Bool) { if (rng.nextFloat() < 0.3f) set (p, d.id, rng.nextBool() ? 1.0f : 0.0f); continue; }
        // Move from the current value rather than jumping anywhere: rolls stay related to the sound you had.
        auto* prm = p.apvts.getParameter (juce::String (d.id));
        if (prm == nullptr) continue;
        const float cur = prm->getValue();
        const float target = d.kind == sc::Kind::Float ? juce::jlimit (0.0f, ceiling (d.id), cur + (rng.nextFloat() * 2.0f - 1.0f) * 0.45f)
                                                       : rng.nextFloat() * ceiling (d.id);
        set (p, d.id, target);
    }

    if (s == sc::SecCorona)
    {
        // keep at least one stage running
        bool any = false;
        for (int k = 1; k <= 3; ++k) any = any || p.apvts.getRawParameterValue ("c.s" + juce::String (k) + ".on")->load() >= 0.5f;
        if (! any) set (p, "c.s1.on", 1.0f);
    }
    if (s == sc::SecPulsar)
    {
        sc::Rng r ((uint32_t) rng.nextInt());
        for (int k = 0; k < 4; ++k)
        {
            sc::StepPattern pat;
            for (int i = 0; i < 32; ++i) pat.v[(size_t) i] = i % 4 == 0 ? 0.7f + r.uni() * 0.3f : (r.uni() < 0.45f ? std::round (r.uni() * 20.0f) / 20.0f : 0.0f);
            p.setPattern (k, pat);
        }
    }
    if (s == sc::SecNebula || s == sc::SecCorona)
    {
        sc::Rng r ((uint32_t) rng.nextInt());
        const int first = s == sc::SecNebula ? 0 : 2;
        for (int e = first; e < first + 2; ++e)
            p.setEnvShape (e, r.uni() < 0.5f ? sc::EnvShape::random (r, 4 + (int) (r.uni() * 6)) : sc::EnvShape::preset ((int) (r.uni() * 12)));
    }
}
} // namespace randomizer
