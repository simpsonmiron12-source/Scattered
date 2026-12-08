#pragma once
// Scattered - every parameter in one table.
// The JUCE processor builds its AudioProcessorValueTreeState from this table, the editor builds its knobs from it,
// and the engine looks its values up by id. Add a parameter here and it appears everywhere.

#include "Common.h"
#include <map>
#include <stdexcept>

namespace sc
{
enum Section { SecGlobal = 0, SecNebula = 1, SecCorona = 2, SecPulsar = 3 };
enum class Kind { Float, Int, Bool, Choice };

struct ParamDef
{
    std::string id, name, label, unit;
    Section section = SecGlobal;
    Kind kind = Kind::Float;
    float min = 0, max = 1, def = 0, skew = 1;     // skew uses JUCE's NormalisableRange convention
    std::vector<std::string> choices;

    float toNorm (float v) const
    {
        if (max <= min) return 0.0f;
        const float p = clampf ((v - min) / (max - min), 0.0f, 1.0f);
        return skew == 1.0f ? p : std::pow (p, skew);
    }
    float fromNorm (float n) const
    {
        n = clampf (n, 0.0f, 1.0f);
        float v = min + (max - min) * (skew == 1.0f || n <= 0.0f ? n : std::exp (std::log (n) / skew));
        if (kind != Kind::Float) v = std::round (v);
        return clampf (v, min, max);
    }
};

inline float skewForCentre (float mn, float mx, float centre) { return std::log (0.5f) / std::log ((centre - mn) / (mx - mn)); }

// ------------------------------------------------------------------ choice lists
inline std::vector<std::string> divisionNames()
{
    std::vector<std::string> v; for (auto& d : divisions()) v.emplace_back (d.name); return v;
}
inline const std::vector<std::string>& scaleNames()
{
    static const std::vector<std::string> s { "Chromatic", "Major", "Minor", "Harmonic Minor", "Dorian", "Phrygian", "Lydian",
        "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Whole Tone", "Major Chord", "Minor Chord", "Sus4 Chord",
        "Dominant 7th", "Fifths", "Octaves" };
    return s;
}
inline const std::vector<int>& scaleSteps (int i)
{
    static const std::vector<std::vector<int>> s {
        { 0,1,2,3,4,5,6,7,8,9,10,11 }, { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,10 }, { 0,2,3,5,7,8,11 }, { 0,2,3,5,7,9,10 },
        { 0,1,3,5,7,8,10 }, { 0,2,4,6,7,9,11 }, { 0,2,4,5,7,9,10 }, { 0,2,4,7,9 }, { 0,3,5,7,10 }, { 0,2,4,6,8,10 },
        { 0,4,7 }, { 0,3,7 }, { 0,5,7 }, { 0,4,7,10 }, { 0,7 }, { 0 } };
    return s[(size_t) std::clamp (i, 0, (int) s.size() - 1)];
}
// Quantise a pitch given in scale steps: in Chromatic one step is a semitone; in a chord one step is the next chord tone.
inline float scaleStepsToSemitones (int steps, int scale)
{
    const auto& sc = scaleSteps (scale);
    const int n = (int) sc.size();
    const int oct = (int) std::floor ((float) steps / (float) n);
    const int idx = steps - oct * n;
    return (float) (oct * 12 + sc[(size_t) idx]);
}
inline const std::vector<std::string>& ratioLockNames()
{
    static const std::vector<std::string> r { "Off", "1:4", "1:3", "1:2", "2:3", "1:1", "3:2", "2:1", "3:1", "4:1", "8:1" };
    return r;
}
inline float ratioLockValue (int i)
{
    static const float r[] { 0, 0.25f, 1.0f / 3, 0.5f, 2.0f / 3, 1, 1.5f, 2, 3, 4, 8 };
    return r[std::clamp (i, 0, 10)];
}

// The 19 Corona distortion algorithms (all original to Scattered).
inline const std::vector<std::string>& distortionNames()
{
    static const std::vector<std::string> d { "Soft Clip", "Hard Clip", "Tube", "Tape", "Diode", "Fuzz", "Foldback",
        "Sine Fold", "Triangle Fold", "Full Rectify", "Half Rectify", "Bit Crush", "Sample Crush", "Phase Bend",
        "Odd Harmonic", "Even Harmonic", "Sigmoid Morph", "Squash", "Splatter" };
    return d;
}

// ------------------------------------------------------------------ FX modules
enum FxType { FxNone, FxBitReducer, FxChorus, FxFlanger, FxPhaser, FxFreqShift, FxFilter, FxEq, FxComp, FxDistortion, FxDelay, FxReverb, FxTypeCount };

struct FxParamSpec
{
    const char* name = "";
    float min = 0, max = 1, def = 0, centre = 0;       // centre > 0 -> skewed range
    Kind kind = Kind::Float;
    std::vector<std::string> choices;
    const char* unit = "";
    bool used = true;

    float fromNorm (float n) const
    {
        n = clampf (n, 0.0f, 1.0f);
        if (kind == Kind::Choice) return std::round (n * (float) (choices.size() - 1));
        if (kind == Kind::Bool)   return n >= 0.5f ? 1.0f : 0.0f;
        float v = centre > 0 ? min + (max - min) * (n <= 0 ? 0.0f : std::exp (std::log (n) / skewForCentre (min, max, centre))) : min + (max - min) * n;
        return kind == Kind::Int ? std::round (v) : v;
    }
    float toNorm (float v) const
    {
        if (kind == Kind::Choice) return choices.size() > 1 ? v / (float) (choices.size() - 1) : 0.0f;
        if (kind == Kind::Bool)   return v >= 0.5f ? 1.0f : 0.0f;
        const float p = clampf ((v - min) / (max - min), 0.0f, 1.0f);
        return centre > 0 ? std::pow (p, skewForCentre (min, max, centre)) : p;
    }
};

inline const char* fxTypeName (int t)
{
    static const char* n[] { "Off", "Bit Reducer", "Chorus", "Flanger", "Phaser", "Freq Shifter", "Filter", "EQ", "Compressor", "Distortion", "Delay", "Reverb" };
    return n[std::clamp (t, 0, FxTypeCount - 1)];
}

inline const std::array<FxParamSpec, 6>& fxSpecs (int type)
{
    static const auto table = []
    {
        std::array<std::array<FxParamSpec, 6>, FxTypeCount> t {};
        auto F = [] (const char* n, float mn, float mx, float d, float c = 0, const char* u = "") { FxParamSpec s; s.name = n; s.min = mn; s.max = mx; s.def = d; s.centre = c; s.unit = u; return s; };
        auto C = [] (const char* n, std::vector<std::string> ch, float d) { FxParamSpec s; s.name = n; s.kind = Kind::Choice; s.choices = std::move (ch); s.def = d; s.min = 0; s.max = (float) (s.choices.size() - 1); return s; };
        auto B = [] (const char* n, float d) { FxParamSpec s; s.name = n; s.kind = Kind::Bool; s.def = d; return s; };
        FxParamSpec none; none.used = false; none.name = "";
        for (auto& row : t) row.fill (none);

        t[FxBitReducer] = { F ("Bits", 1, 16, 8, 0, "bit"), F ("Downsample", 1, 64, 4, 8, "x"), F ("Jitter", 0, 1, 0), none, none, none };
        t[FxChorus]     = { F ("Rate", 0.02f, 500, 0.6f, 4, "Hz"), F ("Depth", 0, 12, 4, 0, "ms"), F ("Delay", 2, 40, 12, 0, "ms"),
                            F ("Feedback", -0.9f, 0.9f, 0), F ("Stereo", 0, 180, 90, 0, "deg"), F ("Voices", 1, 4, 2) };
        t[FxFlanger]    = { F ("Rate", 0.02f, 20, 0.3f, 1, "Hz"), F ("Depth", 0, 5, 2, 0, "ms"), F ("Delay", 0.1f, 8, 1, 0, "ms"),
                            F ("Feedback", -0.95f, 0.95f, 0.6f), F ("Stereo", 0, 180, 90, 0, "deg"), none };
        t[FxPhaser]     = { F ("Rate", 0.02f, 20, 0.4f, 1, "Hz"), F ("Depth", 0, 1, 0.7f), F ("Centre", 100, 8000, 800, 800, "Hz"),
                            F ("Feedback", -0.95f, 0.95f, 0.5f), F ("Stages", 2, 32, 8), B ("Barberpole", 0) };
        t[FxFreqShift]  = { F ("Shift", -2000, 2000, 30, 0, "Hz"), F ("Fine", -10, 10, 0, 0, "Hz"), F ("Feedback", 0, 0.95f, 0),
                            B ("Stereo Flip", 1), none, none };
        t[FxFilter]     = { C ("Type", { "LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "BP 24" }, 1), F ("Cutoff", 20, 20000, 2000, 1000, "Hz"),
                            F ("Resonance", 0, 1, 0.2f), F ("Drive", 0, 1, 0), F ("Env Follow", -1, 1, 0), F ("Env Speed", 1, 500, 80, 60, "ms") };
        t[FxEq]         = { C ("Mode", { "Parametric", "Shelving" }, 0), F ("Freq 1", 30, 2000, 200, 300, "Hz"), F ("Gain 1", -18, 18, 0, 0, "dB"),
                            F ("Freq 2", 500, 18000, 4000, 3000, "Hz"), F ("Gain 2", -18, 18, 0, 0, "dB"), F ("Width", 0.2f, 4, 0.9f, 1) };
        t[FxComp]       = { F ("Threshold", -60, 0, -20, 0, "dB"), F ("Ratio", 1, 20, 4, 4), F ("Attack", 0.1f, 200, 10, 15, "ms"),
                            F ("Release", 5, 2000, 150, 200, "ms"), F ("Makeup", 0, 24, 0, 0, "dB"), F ("Warmth", 0, 1, 0) };
        t[FxDistortion] = { C ("Mode", { "Soft", "Hard", "Foldback", "Crunch" }, 0), F ("Drive", 0, 1, 0.4f), F ("Crunch", 0, 1, 0.3f),
                            F ("HP", 20, 2000, 20, 200, "Hz"), F ("LP", 1000, 20000, 20000, 6000, "Hz"), none };
        t[FxDelay]      = { C ("Time", divisionNames(), 9), F ("Feedback", 0, 0.95f, 0.4f), C ("Mode", { "Stereo", "Ping-Pong" }, 0),
                            F ("HP", 20, 2000, 80, 200, "Hz"), F ("LP", 1000, 20000, 8000, 6000, "Hz"), F ("Spread", 0, 1, 0.2f) };
        t[FxReverb]     = { F ("Size", 0, 1, 0.6f), F ("Pre-delay", 0, 250, 10, 0, "ms"), F ("Damping", 0, 1, 0.4f),
                            F ("HP", 20, 2000, 100, 200, "Hz"), F ("Width", 0, 1, 1), B ("Freeze", 0) };
        return t;
    }();
    return table[(size_t) std::clamp (type, 0, FxTypeCount - 1)];
}

// Which modules each section offers, in menu order (index 0 is always Off).
inline const std::vector<int>& sectionFxList (Section s)
{
    static const std::vector<int> neb { FxNone, FxBitReducer, FxChorus, FxDistortion, FxFilter, FxPhaser, FxReverb, FxDelay };
    static const std::vector<int> cor { FxNone, FxBitReducer, FxChorus, FxComp, FxFilter, FxFlanger, FxFreqShift, FxPhaser, FxReverb, FxDelay };
    static const std::vector<int> pul { FxNone, FxDelay, FxFilter, FxReverb, FxEq, FxComp, FxDistortion };
    return s == SecNebula ? neb : s == SecCorona ? cor : pul;
}
inline std::vector<std::string> sectionFxNames (Section s)
{
    std::vector<std::string> v; for (int t : sectionFxList (s)) v.emplace_back (fxTypeName (t)); return v;
}

// ------------------------------------------------------------------ the table
class ParamTable
{
public:
    static const ParamTable& get() { static const ParamTable t; return t; }

    const std::vector<ParamDef>& all() const { return defs; }
    int size() const                         { return (int) defs.size(); }
    const ParamDef& operator[] (int i) const { return defs[(size_t) i]; }
    int index (const std::string& id) const
    {
        auto it = lookup.find (id);
        if (it == lookup.end()) throw std::runtime_error ("Unknown parameter id: " + id);
        return it->second;
    }
    bool has (const std::string& id) const   { return lookup.count (id) > 0; }

private:
    std::vector<ParamDef> defs;
    std::map<std::string, int> lookup;

    void add (ParamDef d) { lookup[d.id] = (int) defs.size(); defs.push_back (std::move (d)); }
    void flt (Section s, const std::string& id, const std::string& name, const std::string& label, float mn, float mx, float df,
              float centre = 0, const std::string& unit = "")
    {
        ParamDef d; d.id = id; d.name = name; d.label = label; d.section = s; d.min = mn; d.max = mx; d.def = df; d.unit = unit;
        d.skew = centre > 0 ? skewForCentre (mn, mx, centre) : 1.0f; add (d);
    }
    void integer (Section s, const std::string& id, const std::string& name, const std::string& label, int mn, int mx, int df, const std::string& unit = "")
    {
        ParamDef d; d.id = id; d.name = name; d.label = label; d.section = s; d.kind = Kind::Int; d.min = (float) mn; d.max = (float) mx; d.def = (float) df; d.unit = unit; add (d);
    }
    void boolean (Section s, const std::string& id, const std::string& name, const std::string& label, bool df)
    {
        ParamDef d; d.id = id; d.name = name; d.label = label; d.section = s; d.kind = Kind::Bool; d.min = 0; d.max = 1; d.def = df ? 1.0f : 0.0f; add (d);
    }
    void choice (Section s, const std::string& id, const std::string& name, const std::string& label, std::vector<std::string> ch, int df)
    {
        ParamDef d; d.id = id; d.name = name; d.label = label; d.section = s; d.kind = Kind::Choice; d.choices = std::move (ch);
        d.min = 0; d.max = (float) (d.choices.size() - 1); d.def = (float) df; add (d);
    }
    void fxSlot (Section s, const std::string& p, const std::string& niceName, int defType = 0)
    {
        choice (s, p + ".type", niceName + " Type", "Type", sectionFxNames (s), defType);
        const auto& spec = fxSpecs (sectionFxList (s)[(size_t) defType]);
        for (int i = 1; i <= 6; ++i)
            flt (s, p + ".p" + std::to_string (i), niceName + " P" + std::to_string (i), "P" + std::to_string (i), 0, 1,
                 defType != 0 && spec[(size_t) i - 1].used ? spec[(size_t) i - 1].toNorm (spec[(size_t) i - 1].def) : 0.5f);
        flt (s, p + ".mix", niceName + " Mix", "Mix", 0, 1, 1);
        flt (s, p + ".out", niceName + " Output", "Out", -24, 12, 0, 0, "dB");
        boolean (s, p + ".on", niceName + " On", "On", true);
    }
    void looper (Section s, const std::string& p, const std::string& nice)
    {
        flt (s, p + ".rate", nice + " Rate", "Rate", 0.01f, 30, 1, 1, "Hz");
        boolean (s, p + ".sync", nice + " Sync", "Sync", true);
        choice (s, p + ".div", nice + " Division", "Div", divisionNames(), 17);
        flt (s, p + ".hum", nice + " Humanize", "Human", 0, 1, 0);
        boolean (s, p + ".on", nice + " On", "On", true);
    }

    ParamTable()
    {
        const auto divs = divisionNames();

        // ---------------- global (the Scattered layer that ties the three sections together)
        choice (SecGlobal, "g.order", "Chain Order", "Order", { "Nebula > Corona > Pulsar", "Nebula > Pulsar > Corona", "Corona > Nebula > Pulsar",
                                                                "Corona > Pulsar > Nebula", "Pulsar > Nebula > Corona", "Pulsar > Corona > Nebula" }, 0);
        boolean (SecGlobal, "g.nebOn", "Nebula On", "Nebula", true);
        boolean (SecGlobal, "g.corOn", "Corona On", "Corona", true);
        boolean (SecGlobal, "g.pulOn", "Pulsar On", "Pulsar", true);
        boolean (SecGlobal, "g.gravity", "Gravity Well", "Gravity", false);
        flt (SecGlobal, "g.gx", "Gravity X", "X", -1, 1, 0);
        flt (SecGlobal, "g.gy", "Gravity Y", "Y", -1, 1, 0);
        flt (SecGlobal, "g.shatter", "Shatter", "Shatter", 0, 1, 0);
        flt (SecGlobal, "g.in", "Input", "Input", -24, 24, 0, 0, "dB");
        flt (SecGlobal, "g.out", "Output", "Output", -24, 24, 0, 0, "dB");
        flt (SecGlobal, "g.mix", "Dry/Wet", "Dry/Wet", 0, 1, 1);
        flt (SecGlobal, "g.scatter", "Scatter", "Scatter", 0, 1, 1);
        boolean (SecGlobal, "g.classic", "Classic Routing", "Classic", true);
        flt (SecGlobal, "g.followRel", "Follower Release", "Release", 5, 1000, 120, 100, "ms");
        flt (SecGlobal, "g.transSens", "Transient Sensitivity", "Sens", 0, 1, 0.5f);

        // ---------------- Nebula (granular, Portal-style architecture)
        const Section N = SecNebula;
        flt (N, "n.in", "Nebula Input", "Input", -24, 24, 0, 0, "dB");
        flt (N, "n.out", "Nebula Output", "Output", -24, 24, 0, 0, "dB");
        flt (N, "n.mix", "Nebula Dry/Wet", "Dry/Wet", 0, 1, 1);
        flt (N, "n.amount", "Nebula Amount", "Amount", 0, 1, 1);
        choice (N, "n.trigMode", "Grain Trigger", "Trigger", { "Free", "Transients", "Pulsar steps" }, 0);
        boolean (N, "n.reverse", "Nebula Reverse", "Reverse", false);
        boolean (N, "n.stretch", "Stretch", "Stretch", false);
        flt (N, "n.speed", "Speed", "Speed", 0.05f, 1, 1, 0.4f, "x");
        boolean (N, "n.speedSync", "Speed Sync", "Sync", false);
        choice (N, "n.retrig", "Retrigger", "Retrig", [&] { auto v = divs; v.insert (v.begin(), "Off"); return v; }(), 0);
        boolean (N, "n.delayOn", "Grain Delay On", "On", true);
        flt (N, "n.time", "Grain Delay Time", "Time", 0, 2000, 0, 250, "ms");
        boolean (N, "n.timeSync", "Grain Delay Sync", "Sync", false);
        choice (N, "n.timeDiv", "Grain Delay Division", "Div", divs, 12);
        flt (N, "n.fb", "Grain Delay Feedback", "Feedback", 0, 1, 0);
        flt (N, "n.fbHp", "Feedback HP", "HP", 20, 2000, 20, 200, "Hz");
        flt (N, "n.fbLp", "Feedback LP", "LP", 500, 20000, 20000, 5000, "Hz");
        flt (N, "n.density", "Density", "Density", 0.5f, 100, 12, 12, "Hz");
        boolean (N, "n.densSync", "Density Sync", "Sync", false);
        choice (N, "n.densDiv", "Density Division", "Div", divs, 6);
        flt (N, "n.densRnd", "Density Random", "Random", 0, 1, 0);
        flt (N, "n.offset", "Offset", "Offset", 0, 500, 0, 60, "ms");
        choice (N, "n.offsetLock", "Offset Ratio Lock", "Lock", ratioLockNames(), 0);
        flt (N, "n.size", "Grain Size", "Size", 0.5f, 1000, 120, 120, "ms");
        choice (N, "n.sizeLock", "Size Ratio Lock", "Lock", ratioLockNames(), 0);
        flt (N, "n.sizeRnd", "Size Random", "Random", 0, 1, 0);
        integer (N, "n.count", "Count", "Count", 1, 16, 2);
        integer (N, "n.pitch", "Pitch", "Pitch", -24, 24, 0, "st");
        choice (N, "n.scale", "Scale", "Scale", scaleNames(), 0);
        flt (N, "n.pitchRnd", "Pitch Random", "Random", 0, 1, 0);
        flt (N, "n.pan", "Pan", "Pan", -1, 1, 0);
        flt (N, "n.panRnd", "Pan Random", "Random", 0, 1, 0.3f);
        flt (N, "n.shape", "Grain Shape", "Shape", 0, 1, 0.5f);
        flt (N, "n.gMix", "Granulator Dry/Wet", "Grains", 0, 1, 1);
        fxSlot (N, "n.fx1", "Nebula FX 1");
        fxSlot (N, "n.fx2", "Nebula FX 2");
        flt (N, "n.hp", "Nebula Master HP", "HP", 20, 2000, 20, 200, "Hz");
        flt (N, "n.lp", "Nebula Master LP", "LP", 1000, 20000, 20000, 6000, "Hz");
        flt (N, "n.comp", "Nebula Compressor", "Comp", 0, 1, 0);
        flt (N, "n.macro1", "Nebula Macro 1", "Macro 1", 0, 1, 0);
        flt (N, "n.macro2", "Nebula Macro 2", "Macro 2", 0, 1, 0);
        looper (N, "n.env1", "Nebula Env 1");
        looper (N, "n.env2", "Nebula Env 2");

        // ---------------- Corona (3-stage distortion, Thermal-style architecture)
        const Section C = SecCorona;
        flt (C, "c.in", "Corona Input", "Input", -24, 24, 0, 0, "dB");
        flt (C, "c.out", "Corona Output", "Output", -24, 24, 0, 0, "dB");
        flt (C, "c.mix", "Corona Dry/Wet", "Dry/Wet", 0, 1, 1);
        flt (C, "c.amount", "Corona Amount", "Amount", 0, 1, 1);
        for (int s = 1; s <= 3; ++s)
        {
            const std::string p = "c.s" + std::to_string (s), n = "Stage " + std::to_string (s) + " ";
            boolean (C, p + ".on", n + "On", "On", s == 1);
            boolean (C, p + ".solo", n + "Solo", "Solo", false);
            flt (C, p + ".level", n + "Level", "Level", -48, 6, 0, 0, "dB");
            boolean (C, p + ".split", n + "Band Split", "Split", false);
            flt (C, p + ".low", n + "Low", "Low", 20, 20000, s == 1 ? 20.0f : s == 2 ? 250.0f : 2500.0f, 1000, "Hz");
            flt (C, p + ".high", n + "High", "High", 20, 20000, s == 1 ? 250.0f : s == 2 ? 2500.0f : 20000.0f, 1000, "Hz");
            boolean (C, p + ".refilter", n + "Refilter", "Refilter", false);
            flt (C, p + ".drive", n + "Drive", "Drive", 0, 48, 12, 0, "dB");
            boolean (C, p + ".auto", n + "Auto Gain", "Auto", true);
            flt (C, p + ".dOut", n + "Dist Output", "Output", -24, 12, 0, 0, "dB");
            choice (C, p + ".type", n + "Distortion", "Type", distortionNames(), s == 1 ? 0 : s == 2 ? 2 : 6);
            flt (C, p + ".shape", n + "Shape", "Shape", 0, 1, 0.3f);
            flt (C, p + ".depth", n + "AM Depth", "Depth", 0, 1, 0);
            flt (C, p + ".freq", n + "AM Frequency", "Freq", 0.1f, 2000, 4, 20, "Hz");
            flt (C, p + ".clip", n + "Clip", "Clip", 0, 1, 0);
            flt (C, p + ".fbTime", n + "Feedback Time", "Time", 1, 1000, 80, 80, "ms");
            boolean (C, p + ".fbSync", n + "Feedback Sync", "Sync", false);
            choice (C, p + ".fbDiv", n + "Feedback Division", "Div", divs, 6);
            flt (C, p + ".fb", n + "Feedback", "Feedback", 0, 0.95f, 0);
            boolean (C, p + ".follow", n + "Follow", "Follow", false);
            flt (C, p + ".rel", n + "Follow Release", "Release", 5, 2000, 150, 150, "ms");
            fxSlot (C, p + ".fx", n + "FX");
            flt (C, p + ".sides", n + "Sides", "Sides", -1, 1, 0);
            flt (C, p + ".width", n + "Width", "Width", 0, 1, 0);
        }
        flt (C, "c.toneLo", "Tone Low", "Low", -12, 12, 0, 0, "dB");
        flt (C, "c.toneHi", "Tone High", "High", -12, 12, 0, 0, "dB");
        fxSlot (C, "c.fxA", "Corona FX A");
        fxSlot (C, "c.fxB", "Corona FX B");
        flt (C, "c.hp", "Corona Master HP", "HP", 20, 2000, 20, 200, "Hz");
        flt (C, "c.lp", "Corona Master LP", "LP", 1000, 20000, 20000, 6000, "Hz");
        flt (C, "c.comp", "Corona Compressor", "Comp", 0, 1, 0);
        flt (C, "c.macro1", "Corona Macro 1", "Macro 1", 0, 1, 0);
        flt (C, "c.macro2", "Corona Macro 2", "Macro 2", 0, 1, 0);
        looper (C, "c.env1", "Corona Env 1");
        looper (C, "c.env2", "Corona Env 2");

        // ---------------- Pulsar (rhythm FX, Movement-style architecture)
        const Section P = SecPulsar;
        flt (P, "p.in", "Pulsar Input", "Input", -24, 24, 0, 0, "dB");
        flt (P, "p.out", "Pulsar Output", "Output", -24, 24, 0, 0, "dB");
        flt (P, "p.mix", "Pulsar Dry/Wet", "Dry/Wet", 0, 1, 1);
        flt (P, "p.amount", "Pulsar Amount", "Amount", 0, 1, 1);
        for (const char* e : { "A", "B" })
        {
            const std::string p = std::string ("p.") + e, n = std::string ("Engine ") + e + " ";
            boolean (P, p + ".on", n + "On", "On", true);
            boolean (P, p + ".mute", n + "Mute", "Mute", std::string (e) == "B");
            flt (P, p + ".vol", n + "Volume", "Volume", -48, 6, 0, 0, "dB");
            flt (P, p + ".pan", n + "Pan", "Pan", -1, 1, 0);
            for (int s = 1; s <= 4; ++s) fxSlot (P, p + ".fx" + std::to_string (s), n + "FX " + std::to_string (s), (std::string (e) == "A" && s == 1) ? 2 : 0);
        }
        for (int r = 1; r <= 4; ++r)
        {
            const std::string p = "p.r" + std::to_string (r), n = "Rhythm " + std::to_string (r) + " ";
            choice (P, p + ".type", n + "Type", "Type", { "LFO", "Step", "Sidechain" }, r % 2 == 1 ? 1 : 0);
            choice (P, p + ".shape", n + "LFO Shape", "Shape", { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Narrow Pulse", "Wide Pulse",
                                                               "Random", "Smooth Random", "Decay", "Rise", "Stairs" }, 0);
            choice (P, p + ".rate", n + "Rate", "Rate", divs, 6);
            flt (P, p + ".phase", n + "Phase", "Phase", 0, 1, 0);
            flt (P, p + ".chaos", n + "Chaos", "Chaos", 0, 1, 0);
            integer (P, p + ".steps", n + "Steps", "Steps", 1, 32, 16);
            flt (P, p + ".swing", n + "Swing", "Swing", 0, 1, 0);
            choice (P, p + ".stepShape", n + "Step Shape", "Step", { "Pluck", "Decay", "Swell", "Square" }, 1);
            flt (P, p + ".atk", n + "SC Attack", "Attack", 0.1f, 200, 5, 20, "ms");
            flt (P, p + ".rel", n + "SC Release", "Release", 5, 2000, 150, 150, "ms");
            flt (P, p + ".gain", n + "SC Gain", "Gain", 0, 36, 0, 0, "dB");
            flt (P, p + ".offset", n + "SC Offset", "Offset", 0, 100, 0, 0, "ms");
            choice (P, p + ".scMode", n + "SC Mode", "Mode", { "Boost", "Duck" }, 1);
            boolean (P, p + ".full", n + "Full Range", "Full", false);
            flt (P, p + ".flux", n + "Flux", "Flux", -1, 1, 0);
            boolean (P, p + ".on", n + "On", "On", true);
        }
        flt (P, "p.xyX", "Pulsar XY X", "X", 0, 1, 0);
        flt (P, "p.xyY", "Pulsar XY Y", "Y", 0, 1, 0);
    }
};

inline int pidx (const std::string& id) { return ParamTable::get().index (id); }
} // namespace sc
