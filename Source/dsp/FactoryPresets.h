#pragma once
// Scattered - the 400 factory presets.
// 14 are hand-made; the other 386 come from category "recipes" (ranges that work musically for that kind of sound),
// rolled with a fixed seed so every user gets the same library. Every preset is played through the engine
// by tests/engine_test.cpp and must come out finite, audible and at a sane level.

#include "Modulators.h"
#include <set>

namespace sc { namespace presets {

struct ModSpec { int section, source; const char* target; float depth; bool bipolar; };
struct Factory
{
    const char* name;
    std::vector<std::pair<std::string, float>> values;      // plain values (choice = menu index, bool = 0/1)
    std::vector<ModSpec> mods;
    std::vector<std::pair<int, std::vector<float>>> steps;  // rhythm index -> step values
    std::vector<std::pair<int, int>> envPresets;            // envelope index -> built-in shape
};

// Normalised value of an FX slot knob, given the real value it should show.
inline float fx (Section s, int menu, int k, float plain)
{
    const auto& spec = fxSpecs (sectionFxList (s)[(size_t) menu]);
    return spec[(size_t) k].toNorm (plain);
}

inline const std::vector<Factory>& handmade()
{
    static const std::vector<Factory> f {
        { "Init", {}, {}, {}, {} },

        { "Stardust Shimmer",
          { { "n.size", 240 }, { "n.density", 18 }, { "n.count", 3 }, { "n.pitch", 7 }, { "n.scale", 1 }, { "n.pitchRnd", 0.2f },
            { "n.panRnd", 0.9f }, { "n.shape", 0.55f }, { "n.gMix", 0.7f },
            { "n.fx1.type", 6 }, { "n.fx1.p1", fx (SecNebula, 6, 0, 0.85f) }, { "n.fx1.p2", fx (SecNebula, 6, 1, 20) }, { "n.fx1.p3", fx (SecNebula, 6, 2, 0.3f) },
            { "n.fx1.p4", fx (SecNebula, 6, 3, 150) }, { "n.fx1.p5", fx (SecNebula, 6, 4, 1) }, { "n.fx1.p6", 0 }, { "n.fx1.mix", 0.45f },
            { "c.s1.drive", 4 }, { "c.mix", 0.5f }, { "g.pulOn", 0 } },
          { { SecNebula, 0, "n.pitchRnd", 0.3f, false } }, {}, { { 0, 0 } } },

        { "Red Giant Crunch",
          { { "g.nebOn", 0 }, { "c.s1.type", 2 }, { "c.s1.drive", 20 },
            { "c.s2.on", 1 }, { "c.s2.split", 1 }, { "c.s2.low", 200 }, { "c.s2.high", 2500 }, { "c.s2.type", 6 }, { "c.s2.drive", 18 }, { "c.s2.shape", 0.5f },
            { "c.s3.on", 1 }, { "c.s3.split", 1 }, { "c.s3.low", 2500 }, { "c.s3.high", 20000 }, { "c.s3.type", 11 }, { "c.s3.drive", 10 }, { "c.s3.shape", 0.5f }, { "c.s3.level", -6 },
            { "c.toneLo", 2 }, { "c.comp", 0.35f }, { "p.r1.type", 1 }, { "g.mix", 0.9f } },
          { { SecPulsar, 0, "p.A.fx1.p2", 0.35f, false } }, {}, {} },

        { "Pulsar Gate 16ths",
          { { "g.nebOn", 0 }, { "c.s1.drive", 3 }, { "p.A.fx1.type", 0 }, { "p.A.vol", -48 },
            { "p.r1.type", 1 }, { "p.r1.stepShape", 3 }, { "p.r1.rate", 6 }, { "p.r1.steps", 16 } },
          { { SecPulsar, 0, "p.A.vol", 0.89f, false } },
          { { 0, { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 0.6f } } }, {} },

        { "Black Hole",
          { { "n.stretch", 1 }, { "n.speed", 0.25f }, { "n.retrig", 18 }, { "n.reverse", 1 }, { "n.size", 700 }, { "n.count", 6 },
            { "n.density", 6 }, { "n.pitch", -7 }, { "n.scale", 2 }, { "n.time", 600 }, { "n.fb", 0.55f }, { "n.gMix", 0.85f },
            { "n.fx1.type", 6 }, { "n.fx1.p1", fx (SecNebula, 6, 0, 0.95f) }, { "n.fx1.p2", fx (SecNebula, 6, 1, 40) }, { "n.fx1.p3", fx (SecNebula, 6, 2, 0.5f) },
            { "n.fx1.p4", fx (SecNebula, 6, 3, 80) }, { "n.fx1.p5", 1 }, { "n.fx1.p6", 0 }, { "n.fx1.mix", 0.5f },
            { "c.s1.type", 3 }, { "c.s1.drive", 8 }, { "g.pulOn", 0 }, { "g.mix", 0.8f } },
          {}, {}, {} },

        { "Solar Wind Echo",
          { { "n.timeSync", 1 }, { "n.timeDiv", 10 }, { "n.fb", 0.65f }, { "n.fbHp", 300 }, { "n.fbLp", 6000 }, { "n.gMix", 0.55f },
            { "n.density", 20 }, { "n.size", 90 }, { "n.pitchRnd", 0.15f }, { "n.scale", 9 }, { "c.s1.type", 3 }, { "c.s1.drive", 10 }, { "g.pulOn", 0 } },
          {}, {}, {} },

        { "Meteor Shatter",
          { { "g.shatter", 0.8f }, { "n.density", 1.5f }, { "n.size", 60 }, { "n.count", 4 }, { "n.offset", 30 }, { "n.pitchRnd", 0.6f },
            { "n.scale", 9 }, { "n.panRnd", 1 }, { "p.r1.type", 1 }, { "p.A.fx1.type", 0 }, { "c.s1.type", 5 }, { "c.s1.drive", 14 } },
          {}, { { 0, { 1, 0, 0, 0.7f, 0, 0, 1, 0, 0, 0.6f, 0, 0, 1, 0, 0.8f, 0 } } }, {} },

        { "Event Horizon Bus",
          { { "g.nebOn", 0 }, { "g.pulOn", 0 }, { "c.s1.type", 0 }, { "c.s1.drive", 6 },
            { "c.s2.on", 1 }, { "c.s2.split", 1 }, { "c.s2.low", 2000 }, { "c.s2.high", 20000 }, { "c.s2.type", 15 }, { "c.s2.drive", 4 }, { "c.s2.shape", 0.4f }, { "c.s2.level", -10 },
            { "c.comp", 0.3f }, { "c.mix", 0.6f } },
          {}, {}, {} },

        { "Supernova Sweep",
          { { "g.nebOn", 0 }, { "g.pulOn", 0 }, { "c.s1.type", 7 }, { "c.s1.drive", 14 }, { "c.s1.fx.type", 4 },
            { "c.s1.fx.p1", fx (SecCorona, 4, 0, 1) }, { "c.s1.fx.p2", fx (SecCorona, 4, 1, 1200) }, { "c.s1.fx.p3", fx (SecCorona, 4, 2, 0.5f) },
            { "c.s1.fx.p4", 0 }, { "c.s1.fx.p5", fx (SecCorona, 4, 4, 0) }, { "c.s1.fx.p6", fx (SecCorona, 4, 5, 80) },
            { "c.env1.div", 17 }, { "c.env2.div", 18 } },
          { { SecCorona, 0, "c.s1.shape", 0.6f, false }, { SecCorona, 1, "c.s1.fx.p2", 0.5f, false } }, {}, { { 2, 1 }, { 3, 2 } } },

        { "Orbit Pan",
          { { "g.nebOn", 0 }, { "g.corOn", 0 }, { "p.r1.type", 0 }, { "p.r1.shape", 0 }, { "p.r1.rate", 17 },
            { "p.A.fx1.type", 3 }, { "p.A.fx1.mix", 0.3f } },
          { { SecPulsar, 0, "p.A.pan", 1.0f, false } }, {}, {} },

        { "Granular Glitch Bus",
          { { "n.densSync", 1 }, { "n.densDiv", 6 }, { "n.sizeLock", 5 }, { "n.pitchRnd", 0.4f }, { "n.scale", 15 }, { "n.gMix", 0.8f },
            { "n.fx1.type", 1 }, { "n.fx1.p1", fx (SecNebula, 1, 0, 6) }, { "n.fx1.p2", fx (SecNebula, 1, 1, 3) }, { "n.fx1.p3", 0 }, { "n.fx1.mix", 0.4f },
            { "p.r1.type", 1 }, { "p.r1.stepShape", 0 }, { "p.A.fx1.type", 0 }, { "p.A.vol", -24 } },
          { { SecPulsar, 0, "p.A.vol", 0.44f, false } },
          { { 0, { 1, 0.3f, 0.8f, 0, 1, 0, 0.5f, 0.9f, 1, 0.2f, 0.7f, 0, 1, 0.6f, 0, 0.4f } } }, {} },

        // Templates: one section on and everything else neutral, to build your own sound from.
        { "Template - Grains only", { { "g.corOn", 0 }, { "g.pulOn", 0 } }, {}, {}, {} },
        { "Template - Heat only",   { { "g.nebOn", 0 }, { "g.pulOn", 0 } }, {}, {}, {} },
        { "Template - Rhythm only", { { "g.nebOn", 0 }, { "g.corOn", 0 }, { "p.A.fx1.type", 0 } },
          { { SecPulsar, 0, "p.A.vol", 0.89f, false } }, {}, {} },
    };
    return f;
}
struct Meta { const char* name; const char* category; const char* tags; };
const Meta metas[] {
    { "Init", "Templates", "start" },
    { "Stardust Shimmer", "Grains", "pads vocals bright wide reverb" },
    { "Red Giant Crunch", "Heat", "drums bass aggressive multiband" },
    { "Pulsar Gate 16ths", "Rhythm", "pads synths gate tempo" },
    { "Black Hole", "Grains", "pads ambient dark reverse stretch" },
    { "Solar Wind Echo", "Grains", "vocals guitar delay feedback" },
    { "Meteor Shatter", "Hybrid", "drums glitch shatter fuzz" },
    { "Event Horizon Bus", "Heat", "mix bus subtle glue saturation" },
    { "Supernova Sweep", "Heat", "synths moving filter wavefold" },
    { "Orbit Pan", "Rhythm", "stereo autopan subtle" },
    { "Granular Glitch Bus", "Hybrid", "drums loops glitch bitcrush" },
    { "Template - Grains only", "Templates", "start nebula" },
    { "Template - Heat only", "Templates", "start corona" },
    { "Template - Rhythm only", "Templates", "start pulsar gate" },
};

inline const Meta* metaFor (const std::string& name)
{
    for (auto& m : metas) if (name == m.name) return &m;
    return nullptr;
}

struct PresetMod { int section, source; std::string target; float depth; bool bipolar; };
struct PresetData
{
    std::string name, category, tags;
    std::vector<std::pair<std::string, float>> values;      // plain values
    std::vector<PresetMod> mods;
    std::vector<std::pair<int, std::vector<float>>> steps;
    std::vector<std::pair<int, int>> envPresets;
};

//==============================================================================
class Generator
{
public:
    Generator (uint32_t seed) : r (seed) {}
    PresetData p;

    float uni (float a, float b) { return a + (b - a) * r.uni(); }
    bool chance (float c)        { return r.uni() < c; }
    int pick (int n)             { return std::min (n - 1, (int) (r.uni() * (float) n)); }
    template <typename T> T choose (std::initializer_list<T> v) { return *(v.begin() + pick ((int) v.size())); }

    void set (const std::string& id, float v) { p.values.push_back ({ id, v }); }
    void mod (int sec, int src, const std::string& target, float depth, bool bipolar = false) { p.mods.push_back ({ sec, src, target, depth, bipolar }); }
    // modulate a control from where the preset sets it up to `to` (in plain units) at full source value
    void modTo (int sec, int src, const std::string& target, float from, float to)
    {
        const auto& d = ParamTable::get()[pidx (target)];
        mod (sec, src, target, d.toNorm (to) - d.toNorm (from));
    }
    // FX slot with a module and chosen plain values; anything not given uses that module's default
    void fx (Section s, const std::string& pre, int menu, std::initializer_list<std::pair<int, float>> plain, float mix)
    {
        set (pre + ".type", (float) menu);
        const auto& spec = fxSpecs (sectionFxList (s)[(size_t) menu]);
        for (int k = 0; k < 6; ++k)
        {
            if (! spec[(size_t) k].used) continue;
            float v = spec[(size_t) k].def;
            for (auto& [i, pv] : plain) if (i == k) v = pv;
            set (pre + ".p" + std::to_string (k + 1), spec[(size_t) k].toNorm (v));
        }
        set (pre + ".mix", mix);
    }
    std::vector<float> pattern (int style)
    {
        std::vector<float> v (32, 0.0f);
        for (int i = 0; i < 32; ++i)
        {
            switch (style)
            {
                case 0:  v[(size_t) i] = i % 4 == 0 ? 1.0f : (chance (0.35f) ? uni (0.3f, 0.9f) : 0.0f); break;            // accented
                case 1:  v[(size_t) i] = (i % 2 == 0 || chance (0.3f)) ? uni (0.6f, 1.0f) : 0.0f; break;                    // busy gate
                case 2:  v[(size_t) i] = std::round (uni (0.0f, 1.0f) * 4.0f) / 4.0f; break;                               // stepped levels
                default: v[(size_t) i] = (i % 8 == 0 || i % 8 == 3 || i % 8 == 6) ? 1.0f : (chance (0.15f) ? 0.5f : 0.0f);  // tresillo
            }
        }
        return v;
    }
private:
    Rng r;
};

inline void recipe (Generator& g, const std::string& cat)
{
    auto& p = g.p;
    p.category = cat;
    std::string tags;
    // ---------------------------------------------------------------- shared helpers
    auto nebulaPad = [&] (float sizeLo, float sizeHi)
    {
        g.set ("n.size", g.uni (sizeLo, sizeHi)); g.set ("n.density", g.uni (5, 24)); g.set ("n.count", (float) (2 + g.pick (4)));
        g.set ("n.pitchRnd", g.uni (0.05f, 0.35f)); g.set ("n.panRnd", g.uni (0.5f, 1.0f)); g.set ("n.shape", g.uni (0.5f, 0.85f));
        g.set ("n.offset", g.uni (0, 120)); g.set ("n.gMix", g.uni (0.55f, 0.85f));
    };
    auto reverb = [&] (Section s, const std::string& pre, float mixLo, float mixHi)
    {
        const int menu = s == SecNebula ? 6 : s == SecCorona ? 8 : 3;
        g.fx (s, pre, menu, { { 0, g.uni (0.65f, 0.95f) }, { 1, g.uni (5, 60) }, { 2, g.uni (0.2f, 0.6f) }, { 3, g.uni (80, 260) }, { 4, 1.0f } }, g.uni (mixLo, mixHi));
    };
    auto lightHeat = [&] (float lo, float hi)
    {
        g.set ("c.s1.type", (float) g.choose ({ 0, 2, 3 })); g.set ("c.s1.drive", g.uni (lo, hi)); g.set ("c.mix", g.uni (0.3f, 0.6f));
    };
    auto gateRhythm = [&] (int r, const std::string& engineVol, float volBase)
    {
        const std::string pre = "p.r" + std::to_string (r + 1);
        g.set (pre + ".type", 1); g.set (pre + ".rate", (float) g.choose ({ 6, 6, 7, 9 })); g.set (pre + ".steps", (float) g.choose ({ 8, 12, 16, 16, 32 }));
        g.set (pre + ".stepShape", (float) g.pick (4)); g.set (pre + ".swing", g.chance (0.4f) ? g.uni (0.1f, 0.45f) : 0.0f);
        g.set (engineVol, volBase);
        g.modTo (SecPulsar, r, engineVol, volBase, 0.0f);
        p.steps.push_back ({ r, g.pattern (g.pick (4)) });
    };
    auto envs = [&] (int first)
    {
        p.envPresets.push_back ({ first, g.choose ({ 0, 1, 8, 10, 11 }) });
        p.envPresets.push_back ({ first + 1, g.choose ({ 0, 1, 2, 3, 6 }) });
        const std::string e = first == 0 ? "n.env" : "c.env";
        g.set (e + "1.div", (float) g.choose ({ 15, 17, 18, 19 })); g.set (e + "2.div", (float) g.choose ({ 12, 15, 17, 18 }));
    };

    if (cat == "Ambient")
    {
        g.set ("g.pulOn", 0);
        nebulaPad (220, 800);
        const int pitch = g.choose ({ 0, 0, 12, 7, -12, 5 });
        g.set ("n.pitch", (float) pitch); g.set ("n.scale", (float) g.choose ({ 1, 2, 8, 9, 15, 16 }));
        if (g.chance (0.4f)) { g.set ("n.stretch", 1); g.set ("n.speed", g.choose ({ 0.25f, 0.5f, 1.0f / 3 })); g.set ("n.retrig", (float) g.choose ({ 18, 19 })); tags += " stretch"; }
        if (g.chance (0.5f)) { g.set ("n.time", g.uni (180, 700)); g.set ("n.fb", g.uni (0.2f, 0.55f)); g.set ("n.fbLp", g.uni (2000, 7000)); g.set ("n.gMix", g.uni (0.5f, 0.75f)); tags += " echo"; }
        reverb (SecNebula, "n.fx1", 0.3f, 0.6f);
        if (g.chance (0.5f)) g.fx (SecNebula, "n.fx2", 2, { { 0, g.uni (0.2f, 0.8f) }, { 1, g.uni (3, 6) }, { 2, g.uni (10, 16) }, { 4, g.uni (90, 160) }, { 5, 3 } }, g.uni (0.3f, 0.5f));
        lightHeat (2, 8);
        g.mod (SecNebula, 2, "n.size", 0.3f); g.mod (SecNebula, 2, "n.fx1.mix", 0.3f);
        g.mod (SecNebula, 3, "n.pitchRnd", 0.4f); g.mod (SecNebula, 3, "n.density", -0.3f);
        g.mod (SecNebula, 0, "n.pan", 0.3f, true); g.mod (SecNebula, 1, "n.shape", 0.2f);
        envs (0);
        tags = "ambient pads wide reverb" + tags + (pitch > 0 ? " shimmer" : pitch < 0 ? " dark" : "");
    }
    else if (cat == "Grains")
    {
        g.set ("g.pulOn", 0);
        g.set ("n.size", g.uni (15, 160)); g.set ("n.density", g.uni (8, 60)); g.set ("n.count", (float) (1 + g.pick (4)));
        if (g.chance (0.35f)) { g.set ("n.reverse", 1); tags += " reverse"; }
        g.set ("n.pitchRnd", g.uni (0.1f, 0.6f)); g.set ("n.scale", (float) g.choose ({ 0, 8, 9, 15 })); g.set ("n.sizeRnd", g.uni (0, 0.6f));
        g.set ("n.densRnd", g.uni (0, 0.6f)); g.set ("n.panRnd", g.uni (0.3f, 1)); g.set ("n.shape", g.uni (0.2f, 0.7f)); g.set ("n.gMix", g.uni (0.7f, 1));
        const int fxk = g.pick (3);
        if (fxk == 0)      { g.fx (SecNebula, "n.fx1", 1, { { 0, g.uni (6, 12) }, { 1, g.uni (1, 6) } }, g.uni (0.4f, 0.8f)); tags += " bitcrush"; }
        else if (fxk == 1) { g.fx (SecNebula, "n.fx1", 4, { { 0, (float) g.choose ({ 0, 1 }) }, { 1, g.uni (1200, 6000) }, { 2, g.uni (0.2f, 0.6f) }, { 4, g.uni (0.3f, 0.8f) } }, 1.0f); tags += " filter"; }
        else               { g.fx (SecNebula, "n.fx1", 5, { { 0, g.uni (0.1f, 2) }, { 1, g.uni (0.4f, 0.9f) }, { 4, (float) g.choose ({ 4, 8, 12 }) } }, g.uni (0.4f, 0.7f)); tags += " phaser"; }
        g.set ("c.s1.type", (float) g.choose ({ 0, 1, 5, 11 })); g.set ("c.s1.drive", g.uni (4, 14)); g.set ("c.mix", g.uni (0.4f, 0.8f));
        g.mod (SecNebula, 2, "n.density", 0.4f); g.mod (SecNebula, 2, "n.sizeRnd", 0.4f);
        g.mod (SecNebula, 3, "n.pitchRnd", 0.4f); g.mod (SecNebula, 3, "n.fx1.p2", 0.3f);
        g.mod (SecNebula, 0, "n.size", 0.25f, true);
        envs (0);
        tags = "textures grains glitch" + tags;
    }
    else if (cat == "Heat" || cat == "Bass" || cat == "Lo-fi")
    {
        g.set ("g.nebOn", 0); g.set ("g.pulOn", 0);
        const int stages = cat == "Bass" ? 2 : cat == "Lo-fi" ? 1 + g.pick (2) : 1 + g.pick (3);
        const float x1 = cat == "Bass" ? g.uni (120, 200) : g.uni (250, 600), x2 = g.uni (2000, 4500);
        for (int s = 0; s < stages; ++s)
        {
            const std::string pre = "c.s" + std::to_string (s + 1);
            g.set (pre + ".on", 1); g.set (pre + ".auto", 1);
            int type;
            if (cat == "Bass")       type = s == 0 ? g.choose ({ 0, 2, 3 }) : g.choose ({ 5, 6, 7, 14, 16, 17 });
            else if (cat == "Lo-fi") type = g.choose ({ 3, 11, 12, 3 });
            else                     type = g.pick (19);
            g.set (pre + ".type", (float) type);
            g.set (pre + ".drive", cat == "Bass" && s == 0 ? g.uni (2, 8) : g.uni (6, 26));
            g.set (pre + ".shape", g.uni (0.1f, 0.8f));
            if (stages > 1)
            {
                g.set (pre + ".split", 1);
                const float lo = s == 0 ? 20.0f : (s == 1 ? x1 : x2), hi = s == stages - 1 ? 20000.0f : (s == 0 ? x1 : x2);
                g.set (pre + ".low", lo); g.set (pre + ".high", hi);
                if (cat == "Bass" && s == 1) g.set (pre + ".refilter", 1);
                g.set (pre + ".level", g.uni (-6, 0));
            }
            if (cat == "Heat" && g.chance (0.2f)) { g.set (pre + ".depth", g.uni (0.1f, 0.4f)); g.set (pre + ".freq", g.uni (2, 12)); }
            if (g.chance (0.15f)) g.set (pre + ".clip", g.uni (0.05f, 0.3f));
            if (g.chance (0.2f))  { g.set (pre + ".fb", g.uni (0.1f, 0.4f)); g.set (pre + ".fbTime", g.uni (20, 200)); }
            g.set (pre + ".width", g.uni (0, 0.5f)); g.set (pre + ".sides", g.uni (-0.2f, 0.5f));
            g.mod (SecCorona, 2, pre + ".drive", 0.3f);
        }
        if (cat == "Lo-fi")
        {
            g.fx (SecCorona, "c.fxA", 4, { { 0, 0 }, { 1, g.uni (2500, 6000) }, { 2, g.uni (0.05f, 0.25f) } }, 1.0f);
            g.fx (SecCorona, "c.fxB", 2, { { 0, g.uni (0.3f, 1.2f) }, { 1, g.uni (1.5f, 4) }, { 2, 8 }, { 4, 20 }, { 5, 1 } }, g.uni (0.3f, 0.6f));
            tags = "lofi tape crushed warm";
        }
        else if (g.chance (0.5f))
        {
            const int m = g.choose ({ 2, 5, 7, 4 });
            if (m == 4) g.fx (SecCorona, "c.fxA", 4, { { 0, 1 }, { 1, g.uni (1200, 9000) }, { 2, g.uni (0.2f, 0.6f) } }, 1.0f);
            else        g.fx (SecCorona, "c.fxA", m, {}, g.uni (0.2f, 0.5f));
        }
        g.set ("c.toneLo", g.uni (-2, 3)); g.set ("c.toneHi", g.uni (-3, 3)); g.set ("c.comp", g.uni (0, 0.45f)); g.set ("c.mix", g.uni (0.65f, 1));
        g.mod (SecCorona, 3, "c.s1.shape", 0.4f); g.mod (SecCorona, 3, "c.toneHi", 0.2f);
        g.mod (SecCorona, 0, "c.s1.shape", 0.2f, true);
        envs (2);
        if (tags.empty()) tags = cat == "Bass" ? "bass multiband growl" : std::string ("distortion saturation") + (stages > 1 ? " multiband" : "");
    }
    else if (cat == "Drums")
    {
        g.set ("c.s1.type", (float) g.choose ({ 2, 3, 0 })); g.set ("c.s1.drive", g.uni (6, 16));
        if (g.chance (0.6f))
        {
            g.set ("c.s1.split", 1); g.set ("c.s1.high", 2500);
            g.set ("c.s2.on", 1); g.set ("c.s2.split", 1); g.set ("c.s2.low", 2500); g.set ("c.s2.high", 20000);
            g.set ("c.s2.type", (float) g.choose ({ 11, 12, 5 })); g.set ("c.s2.drive", g.uni (4, 12)); g.set ("c.s2.level", g.uni (-12, -4));
        }
        g.set ("c.comp", g.uni (0.3f, 0.6f)); g.set ("c.mix", g.uni (0.6f, 1));
        if (g.chance (0.5f))
        {
            g.fx (SecPulsar, "p.A.fx1", 2, { { 0, 1 }, { 1, g.uni (2000, 9000) }, { 2, g.uni (0.1f, 0.4f) } }, 1.0f);
            g.set ("p.r1.type", 1); g.set ("p.r1.stepShape", 0); g.set ("p.r1.rate", 6);
            g.mod (SecPulsar, 0, "p.A.fx1.p2", 0.25f);
            p.steps.push_back ({ 0, g.pattern (0) });
            tags += " filter";
        }
        else { g.set ("g.pulOn", 0); }
        if (g.chance (0.5f))
        {
            g.set ("n.trigMode", 1); g.set ("n.size", g.uni (40, 120)); g.set ("n.count", (float) (1 + g.pick (2)));
            g.set ("n.pitch", (float) g.choose ({ 0, 12, -12, 7 })); g.set ("n.mix", g.uni (0.4f, 0.7f)); g.set ("n.gMix", g.uni (0.6f, 1));
            tags += " transient grains";
        }
        else g.set ("g.nebOn", 0);
        g.mod (SecCorona, 2, "c.s1.drive", 0.3f); g.mod (SecCorona, 3, "c.comp", 0.3f);
        tags = "drums punch" + tags;
    }
    else if (cat == "Vocals")
    {
        g.set ("g.pulOn", 0);
        const int pitch = g.choose ({ 12, 7, 5, -12 });
        g.set ("n.pitch", (float) pitch); g.set ("n.scale", (float) g.choose ({ 1, 2 })); g.set ("n.size", g.uni (120, 300));
        g.set ("n.density", g.uni (12, 30)); g.set ("n.count", (float) (2 + g.pick (2))); g.set ("n.gMix", g.uni (0.35f, 0.6f)); g.set ("n.panRnd", g.uni (0.4f, 0.9f));
        reverb (SecNebula, "n.fx1", 0.4f, 0.6f);
        g.set ("n.timeSync", 1); g.set ("n.timeDiv", (float) g.choose ({ 9, 10, 12 })); g.set ("n.fb", g.uni (0.25f, 0.5f));
        g.set ("c.s1.type", 3); g.set ("c.s1.drive", g.uni (3, 9)); g.set ("c.mix", g.uni (0.4f, 0.7f));
        g.mod (SecNebula, 2, "n.gMix", 0.35f); g.mod (SecNebula, 2, "n.fx1.mix", 0.3f); g.mod (SecNebula, 3, "n.fb", 0.3f);
        envs (0);
        tags = std::string ("vocals delay") + (pitch > 0 ? " shimmer" : " octave down");
    }
    else if (cat == "Rhythm" || cat == "Glitch")
    {
        g.set ("g.nebOn", cat == "Glitch" ? 1.0f : 0.0f);
        lightHeat (2, 6);
        const int f1 = cat == "Glitch" ? g.choose ({ 0, 2, 6 }) : g.choose ({ 2, 2, 1, 3, 4, 6 });
        if (f1 == 2)      { g.fx (SecPulsar, "p.A.fx1", 2, { { 0, (float) g.choose ({ 0, 1 }) }, { 1, g.uni (900, 5000) }, { 2, g.uni (0.2f, 0.6f) } }, 1.0f); g.mod (SecPulsar, 1, "p.A.fx1.p2", 0.35f); tags += " filter"; }
        else if (f1 == 1) { g.fx (SecPulsar, "p.A.fx1", 1, { { 0, (float) g.choose ({ 9, 10, 12 }) }, { 1, g.uni (0.2f, 0.5f) }, { 2, (float) g.pick (2) } }, g.uni (0.25f, 0.45f)); tags += " delay"; }
        else if (f1 == 3) { reverb (SecPulsar, "p.A.fx1", 0.2f, 0.4f); tags += " reverb"; }
        else if (f1 == 4) { g.fx (SecPulsar, "p.A.fx1", 4, { { 1, g.uni (80, 300) }, { 2, g.uni (-6, 6) }, { 3, g.uni (2000, 8000) }, { 4, g.uni (-6, 6) } }, 1.0f); }
        else if (f1 == 6) { g.fx (SecPulsar, "p.A.fx1", 6, { { 0, (float) g.pick (4) }, { 1, g.uni (0.2f, 0.6f) } }, g.uni (0.4f, 0.8f)); tags += " drive"; }
        else              { g.set ("p.A.fx1.type", 0); }
        gateRhythm (0, "p.A.vol", g.uni (-30, -12));
        g.set ("p.r2.type", 0); g.set ("p.r2.shape", (float) g.pick (12)); g.set ("p.r2.rate", (float) g.choose ({ 12, 15, 17, 18 })); g.set ("p.r2.chaos", g.uni (0, 0.4f));
        g.mod (SecPulsar, 1, "p.A.pan", g.uni (0.2f, 0.6f), true);
        if (g.chance (0.5f))
        {
            g.set ("p.B.mute", 0);
            g.fx (SecPulsar, "p.B.fx1", g.choose ({ 1, 3 }), {}, g.uni (0.4f, 0.7f));
            gateRhythm (2, "p.B.vol", g.uni (-30, -14));
            g.set ("p.r4.type", 0); g.set ("p.r4.rate", (float) g.choose ({ 15, 17 }));
            g.mod (SecPulsar, 3, "p.B.pan", 0.5f, true);
            tags += " two-engine";
        }
        if (cat == "Glitch")
        {
            g.set ("g.shatter", g.uni (0.4f, 0.9f)); g.set ("n.trigMode", g.chance (0.5f) ? 2.0f : 0.0f);
            g.set ("n.size", g.uni (20, 90)); g.set ("n.count", (float) (2 + g.pick (4))); g.set ("n.pitchRnd", g.uni (0.3f, 0.8f));
            if (g.chance (0.5f)) g.set ("n.reverse", 1);
            g.fx (SecNebula, "n.fx1", 1, { { 0, g.uni (5, 10) }, { 1, g.uni (1, 8) } }, g.uni (0.3f, 0.7f));
            g.set ("c.s1.type", (float) g.choose ({ 11, 12, 18, 5 })); g.set ("c.s1.drive", g.uni (6, 18));
            g.set ("n.mix", g.uni (0.5f, 0.9f));
            tags = "glitch stutter shatter" + tags;
        }
        else tags = "rhythm gate tempo" + tags;
        g.mod (SecPulsar, 4, "p.B.fx1.mix", 0.3f); g.mod (SecPulsar, 5, "p.A.fx1.mix", 0.0f);
    }
    else // Hybrid
    {
        g.set ("g.order", (float) g.pick (6));
        nebulaPad (60, 400);
        g.set ("n.pitch", (float) g.choose ({ 0, 12, 7, -12 })); g.set ("n.scale", (float) g.choose ({ 1, 2, 8, 9 })); g.set ("n.mix", g.uni (0.4f, 0.8f));
        if (g.chance (0.5f)) reverb (SecNebula, "n.fx1", 0.2f, 0.5f);
        g.set ("c.s1.type", (float) g.pick (19)); g.set ("c.s1.drive", g.uni (4, 18)); g.set ("c.mix", g.uni (0.4f, 0.8f));
        g.fx (SecPulsar, "p.A.fx1", 2, { { 0, 1 }, { 1, g.uni (800, 6000) }, { 2, g.uni (0.2f, 0.5f) } }, 1.0f);
        g.set ("p.r1.type", g.chance (0.5f) ? 1.0f : 0.0f); g.set ("p.r1.rate", (float) g.choose ({ 6, 9, 12, 15 }));
        g.mod (SecPulsar, 0, "p.A.fx1.p2", 0.35f);
        p.steps.push_back ({ 0, g.pattern (g.pick (4)) });
        g.set ("p.mix", g.uni (0.5f, 0.9f));
        if (g.chance (0.3f)) { g.set ("g.gravity", 1); g.set ("g.gx", g.uni (-0.6f, 0.6f)); g.set ("g.gy", g.uni (-0.6f, 0.6f)); tags += " gravity"; }
        if (g.chance (0.3f)) { g.set ("g.shatter", g.uni (0.2f, 0.6f)); tags += " shatter"; }
        g.mod (SecNebula, 2, "n.size", 0.3f); g.mod (SecCorona, 2, "c.s1.drive", 0.3f);
        g.mod (SecGlobal, 0, "n.density", 0.3f);
        envs (0); envs (2);
        tags = "hybrid evolving" + tags;
    }
    p.tags = tags;
}

inline const std::vector<PresetData>& all()
{
    static const std::vector<PresetData> list = []
    {
        std::vector<PresetData> out;
        std::set<std::string> used;
        for (auto& h : handmade())
        {
            PresetData d; d.name = h.name;
            if (auto* m = metaFor (h.name)) { d.category = m->category; d.tags = m->tags; } else d.category = "Hybrid";
            d.values = h.values;
            for (auto& m : h.mods) d.mods.push_back ({ m.section, m.source, m.target, m.depth, m.bipolar });
            d.steps = h.steps; d.envPresets = h.envPresets;
            used.insert (d.name);
            out.push_back (std::move (d));
        }
        static const char* adjectives[] { "Distant", "Frozen", "Burning", "Silent", "Drifting", "Hollow", "Crystal", "Molten", "Electric", "Velvet",
            "Ionized", "Dusty", "Neon", "Lunar", "Solar", "Stellar", "Cosmic", "Orbital", "Polar", "Quantum", "Radiant", "Shattered", "Spectral",
            "Twilight", "Violet", "Amber", "Cobalt", "Ember", "Obsidian", "Prismatic", "Static", "Tidal", "Vapor", "Weightless", "Binary", "Dark",
            "Gilded", "Hyper", "Infinite", "Magnetic", "Phantom", "Rogue", "Sunken", "Wandering", "Northern", "Scarlet", "Glacial", "Restless" };
        struct Cat { const char* name; int count; std::vector<const char*> nouns; };
        const std::vector<Cat> cats {
            { "Ambient", 45, { "Nebula", "Drift", "Horizon", "Aurora", "Haze", "Halo", "Expanse", "Tide", "Veil", "Dawn", "Glow", "Bloom", "Mist", "Cloud", "Sky" } },
            { "Grains", 40, { "Dust", "Particles", "Shards", "Spores", "Sparks", "Fragments", "Swarm", "Debris", "Grit", "Glitter", "Scatter", "Specks" } },
            { "Heat",   45, { "Flare", "Corona", "Furnace", "Magma", "Blaze", "Core", "Forge", "Inferno", "Burn", "Plasma", "Scorch", "Kiln" } },
            { "Bass",   30, { "Gravity", "Mass", "Undertow", "Abyss", "Rumble", "Quake", "Titan", "Pressure", "Depths", "Engine" } },
            { "Drums",  35, { "Impact", "Meteor", "Strike", "Crater", "Pulse Hit", "Collision", "Breaker", "Slam", "Knock", "Rocket" } },
            { "Vocals", 30, { "Choir", "Voices", "Echoes", "Siren", "Chant", "Whisper", "Hymn", "Call", "Signal", "Song" } },
            { "Rhythm", 50, { "Pulse", "Orbit", "Beacon", "Pulsar", "Rotation", "Transit", "Cycle", "Sequence", "Clock", "Relay", "Morse", "Tempo" } },
            { "Glitch", 35, { "Fracture", "Static", "Glitch", "Error", "Rupture", "Splinter", "Stutter", "Fault", "Breakup", "Shatter" } },
            { "Lo-fi",  30, { "Tape", "Radio", "Cassette", "Transmission", "Relic", "Postcard", "Dial", "Archive", "Memory", "Broadcast" } },
            { "Hybrid", 46, { "Odyssey", "Voyage", "Singularity", "Wormhole", "Eclipse", "Comet", "Constellation", "Galaxy", "Supernova", "Event", "Station" } } };
        uint32_t seed = 0x5CA77E7Du;
        for (auto& c : cats)
            for (int i = 0; i < c.count; ++i)
            {
                Generator g (seed += 0x9E3779B1u);
                recipe (g, c.name);
                std::string name;
                for (int tries = 0; tries < 200 && (name.empty() || used.count (name)); ++tries)
                    name = std::string (adjectives[g.pick ((int) (sizeof (adjectives) / sizeof (adjectives[0])))]) + " " + c.nouns[(size_t) g.pick ((int) c.nouns.size())];
                if (used.count (name)) name += " " + std::to_string (i + 2);
                used.insert (name);
                g.p.name = name;
                out.push_back (std::move (g.p));
            }
        return out;
    }();
    return list;
}
}} // namespace sc::presets
