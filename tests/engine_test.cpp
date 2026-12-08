// Scattered engine tests - plain C++, no JUCE. Built and run by every build (ctest).
#include "dsp/ScatteredEngine.h"
#include "dsp/FactoryPresets.h"
#include <cstdio>
#include <functional>
#include <memory>

using namespace sc;
static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

static Transport tr (double sr = 48000, bool playing = false, double bpm = 120) { Transport t; t.sampleRate = sr; t.bpm = bpm; t.playing = playing; return t; }

struct Rig
{
    std::unique_ptr<ScatteredEngine> e = std::make_unique<ScatteredEngine>();
    double sr = 48000;
    Rig() { e->prepare (sr, 512); }
    void set (const std::string& id, float v) { e->setBase (pidx (id), v); }
    // run seconds of audio, return {peak, rms, finite}
    struct Stats { float peak = 0, rms = 0; bool finite = true; std::vector<float> outL; };
    Stats run (double seconds, std::function<float (int)> src, bool keep = false, bool playing = false, const float* sc = nullptr)
    {
        Stats s; double sum = 0; long count = 0;
        const int block = 256; const long total = (long) (seconds * sr);
        std::vector<float> L (block), R (block), S (block);
        Transport t = tr (sr, playing);
        for (long pos = 0; pos < total; pos += block)
        {
            for (int i = 0; i < block; ++i) { L[(size_t) i] = R[(size_t) i] = src ((int) (pos + i)); S[(size_t) i] = sc ? sc[(pos + i) % 48000] : 0.0f; }
            e->process (L.data(), R.data(), block, sc ? S.data() : nullptr, sc ? S.data() : nullptr, t);
            t.ppq += block * t.bpm / 60.0 / sr;
            for (int i = 0; i < block; ++i)
            {
                const float x = L[(size_t) i];
                if (! std::isfinite (x) || ! std::isfinite (R[(size_t) i])) s.finite = false;
                s.peak = std::max (s.peak, std::fabs (x)); sum += (double) x * x; ++count;
                if (keep) s.outL.push_back (x);
            }
        }
        s.rms = (float) std::sqrt (sum / std::max (1L, count));
        return s;
    }
};
static std::function<float (int)> sine (float hz, float amp = 0.5f, double sr = 48000) { return [=] (int n) { return amp * std::sin (2.0f * kPi * hz * (float) (n / sr)); }; }
static std::function<float (int)> noise (float amp = 0.5f) { auto r = std::make_shared<Rng> (99u); return [=] (int) { return amp * r->bi(); }; }
static void soloSection (Rig& r, int s) { r.set ("g.nebOn", s == 0); r.set ("g.corOn", s == 1); r.set ("g.pulOn", s == 2); }

static float dominantFreq (const std::vector<float>& x, double sr)   // zero-crossing estimate
{
    int zc = 0; for (size_t i = 1; i < x.size(); ++i) if ((x[i - 1] < 0) != (x[i] < 0)) ++zc;
    return (float) (zc / 2.0 / (x.size() / sr));
}

int main()
{
    std::printf ("Scattered engine tests\n");
    const auto& T = ParamTable::get();
    std::printf ("  %d parameters\n", T.size());

    // ---------------------------------------------------------------- parameter table
    {
        bool okRange = true, okRound = true;
        std::map<std::string, int> seen; bool dup = false;
        for (int i = 0; i < T.size(); ++i)
        {
            const auto& d = T[i];
            if (seen[d.id]++) dup = true;
            if (d.def < d.min - 1e-4f || d.def > d.max + 1e-4f) { okRange = false; std::printf ("    bad default %s\n", d.id.c_str()); }
            const float back = d.fromNorm (d.toNorm (d.def));
            if (std::fabs (back - d.def) > (d.max - d.min) * 1e-3f + 1e-4f) { okRound = false; std::printf ("    round trip %s %f -> %f\n", d.id.c_str(), d.def, back); }
        }
        CHECK (! dup, "parameter ids are unique");
        CHECK (okRange, "defaults lie inside their ranges");
        CHECK (okRound, "normalise / denormalise round trip");
        for (int t = 0; t < FxTypeCount; ++t)
            for (auto& s : fxSpecs (t)) if (s.used && s.kind == Kind::Float) CHECK (std::fabs (s.fromNorm (s.toNorm (s.def)) - s.def) < (s.max - s.min) * 1e-3f + 1e-3f, "fx spec round trip");
    }

    // ---------------------------------------------------------------- every FX module, every section list
    {
        bool ok = true;
        for (int type = 1; type < FxTypeCount; ++type)
        {
            FxUnit u; u.prepare (48000);
            Rng rng (5);
            std::vector<float> L (256), R (256);
            float pn[6];
            const auto& spec = fxSpecs (type);
            for (int k = 0; k < 6; ++k) pn[k] = spec[(size_t) k].used ? spec[(size_t) k].toNorm (spec[(size_t) k].def) : 0.5f;
            float peak = 0;
            for (int b = 0; b < 400; ++b)
            {
                for (int i = 0; i < 256; ++i) L[(size_t) i] = R[(size_t) i] = 0.5f * rng.bi();
                if (b % 50 == 0) for (int k = 0; k < 6; ++k) pn[k] = rng.uni();     // also try random settings
                u.process (L.data(), R.data(), 256, type, pn, 1.0f, 0.0f, tr());
                for (int i = 0; i < 256; ++i) { if (! std::isfinite (L[(size_t) i])) ok = false; peak = std::max (peak, std::fabs (L[(size_t) i])); }
            }
            if (! ok || peak > 40.0f) { std::printf ("    module %s misbehaved (peak %.2f)\n", fxTypeName (type), peak); ok = false; }
        }
        CHECK (ok, "all 11 FX modules stay finite and bounded with random settings");
    }

    // ---------------------------------------------------------------- Corona: all 19 distortions
    {
        bool ok = true;
        for (int type = 0; type < 19; ++type)
        {
            Rig r; soloSection (r, 1);
            r.set ("c.s1.type", (float) type); r.set ("c.s1.drive", 24); r.set ("c.s1.shape", 0.7f);
            auto s = r.run (0.5, sine (220));
            if (! s.finite || s.peak > 4.0f || s.rms < 0.02f) { ok = false; std::printf ("    %s: peak %.2f rms %.3f\n", distortionNames()[(size_t) type].c_str(), s.peak, s.rms); }
        }
        CHECK (ok, "all 19 Corona distortions produce sound, finite and bounded");

        Rig a; soloSection (a, 1); a.set ("c.s1.drive", 36); a.set ("c.s1.auto", 1);
        auto sa = a.run (1.0, sine (220, 0.25f));
        const float inRms = 0.25f / std::sqrt (2.0f);
        CHECK (std::fabs (gainToDb (sa.rms / inRms)) < 4.0f, "Corona auto gain keeps the level close to the input");

        Rig b; soloSection (b, 1);
        b.set ("c.s1.split", 1); b.set ("c.s1.low", 2000); b.set ("c.s1.high", 20000); b.set ("c.s1.drive", 0); b.set ("c.s1.type", 1); b.set ("c.s1.auto", 0);
        auto sb = b.run (1.0, sine (100, 0.25f));
        CHECK (sb.rms < 0.01f, "Corona band split removes content outside the stage's band");

        Rig c; soloSection (c, 1);
        c.set ("c.s1.on", 1); c.set ("c.s2.on", 1); c.set ("c.s2.solo", 1); c.set ("c.s2.split", 1); c.set ("c.s2.low", 5000); c.set ("c.s2.auto", 0);
        auto scr = c.run (1.0, sine (100, 0.25f));
        CHECK (scr.rms < 0.01f, "Corona solo plays only the soloed stage");
    }

    // ---------------------------------------------------------------- Nebula
    {
        Rig r; soloSection (r, 0);
        auto s = r.run (1.0, sine (440));
        CHECK (s.finite && s.rms > 0.05f, "Nebula granulates a sine into audible output");

        Rig p; soloSection (p, 0);
        p.set ("n.pitch", 12); p.set ("n.size", 80); p.set ("n.density", 40); p.set ("n.count", 1); p.set ("n.panRnd", 0); p.set ("n.shape", 0.5f);
        auto sp = p.run (1.0, sine (300), true);
        std::vector<float> tail (sp.outL.begin() + 12000, sp.outL.end());
        const float f = dominantFreq (tail, 48000);
        CHECK (f > 520 && f < 680, "Nebula pitch +12 steps in Chromatic doubles the frequency");

        Rig q; soloSection (q, 0);
        q.set ("n.pitch", 1); q.set ("n.scale", 11); q.set ("n.size", 80); q.set ("n.density", 40); q.set ("n.count", 1); q.set ("n.panRnd", 0);
        auto sq = q.run (1.0, sine (300), true);
        std::vector<float> tq (sq.outL.begin() + 12000, sq.outL.end());
        const float fq = dominantFreq (tq, 48000);
        CHECK (fq > 340 && fq < 420, "Nebula one step in Major Chord is a major third (300 -> 378 Hz)");

        Rig s2; soloSection (s2, 0);
        s2.set ("n.stretch", 1); s2.set ("n.speed", 0.25f); s2.set ("n.retrig", 13); s2.set ("n.reverse", 1);
        s2.set ("n.time", 300); s2.set ("n.fb", 0.9f); s2.set ("n.gMix", 0.5f); s2.set ("n.count", 16); s2.set ("n.density", 100); s2.set ("n.size", 1000);
        auto ss = s2.run (4.0, noise());
        CHECK (ss.finite && ss.peak <= 4.0f, "Nebula stretch + retrigger + reverse + heavy feedback stays finite and bounded");

        Rig l; soloSection (l, 0);
        l.set ("n.densSync", 1); l.set ("n.densDiv", 9); l.set ("n.sizeLock", 7);
        auto sl = l.run (1.0, sine (200), false, true);
        CHECK (sl.finite && sl.rms > 0.05f, "Nebula tempo-synced density with a size ratio lock");
    }

    // ---------------------------------------------------------------- Pulsar + modulation matrix
    {
        Rig r; soloSection (r, 2);
        r.set ("p.A.fx1.type", 0);                                  // engine A straight through
        r.set ("p.r1.type", 1); r.set ("p.r1.stepShape", 3); r.set ("p.r1.rate", 6); r.set ("p.r1.steps", 2);
        StepPattern pat; pat.v.fill (0); pat.v[0] = 1; pat.v[1] = 0;
        r.e->patterns[0].write (pat);
        ModMatrix m; ModEntry me; me.section = SecPulsar; me.source = 0; me.target = pidx ("p.A.vol"); me.depth = -1.0f; m.add (me);
        r.e->matrix.write (m);
        r.set ("p.A.vol", 6);
        auto s = r.run (2.0, sine (300, 0.3f), true, true);
        // 1/16 at 120 bpm = 6000 samples per step; compare an "on" step with an "off" step
        auto rmsAt = [&] (size_t a) { double q = 0; for (size_t i = a; i < a + 4000; ++i) q += s.outL[i] * s.outL[i]; return std::sqrt (q / 4000); };
        const double on = rmsAt (24000 + 6000 + 1000), off = rmsAt (24000 + 1000);
        CHECK (on > off * 4.0, "Pulsar step rhythm modulates engine A volume in time");

        CHECK (pulsarSourceCanReach (0, "p.A.vol") && ! pulsarSourceCanReach (0, "p.B.vol") && pulsarSourceCanReach (2, "p.B.fx1.p2"), "rhythms 1-2 reach engine A only, 3-4 engine B only");

        Rig sc; soloSection (sc, 2);
        std::vector<float> side (48000, 0.0f); for (int i = 0; i < 48000; ++i) side[(size_t) i] = (i % 12000) < 2000 ? 0.9f : 0.0f;
        sc.set ("p.r1.type", 2); sc.set ("p.r1.scMode", 1); sc.set ("p.A.fx1.type", 0);
        ModMatrix m2; ModEntry e2; e2.section = SecPulsar; e2.source = 0; e2.target = pidx ("p.A.vol"); e2.depth = 1.0f; m2.add (e2);
        sc.e->matrix.write (m2);
        auto ssc = sc.run (1.0, sine (300, 0.3f), false, false, side.data());
        CHECK (ssc.finite, "sidechain rhythm runs");
    }

    // ---------------------------------------------------------------- envelopes
    {
        EnvShape tri = EnvShape::preset (1);
        CHECK (std::fabs (tri.eval (0.5f) - 1.0f) < 1e-3f && std::fabs (tri.eval (0.25f) - 0.5f) < 1e-3f, "envelope triangle shape evaluates correctly");
        LoopEnvelope env; env.shape = EnvShape::preset (2);
        Transport t = tr();
        float v = 0; for (int i = 0; i < 24; ++i) v = env.advance (1000, t, 2.0f, false, 0, 0.0f);   // 0.5 s at 2 Hz -> one cycle exactly
        CHECK (v < 0.05f || v > 0.95f, "envelope loops at its rate");

        Rig r; soloSection (r, 0);
        ModMatrix m; ModEntry me; me.section = SecNebula; me.source = 0; me.target = pidx ("n.pitch"); me.depth = 0.5f; m.add (me);
        r.e->matrix.write (m);
        r.run (0.2, sine (300));
        const float pv = r.e->getCurrent (pidx ("n.pitch"));
        CHECK (pv != 0.0f && pv >= -24 && pv <= 24, "Env 1 modulates Nebula pitch through the matrix");
    }

    {
        Rig r; soloSection (r, 0);
        ModMatrix m; ModEntry me; me.section = SecNebula; me.source = 2; me.target = pidx ("n.shape"); me.depth = 0.0f; me.offset = 0.25f; m.add (me);
        r.e->matrix.write (m);
        r.set ("n.shape", 0.5f);
        r.run (0.05, sine (300));
        CHECK (std::fabs (r.e->getCurrent (pidx ("n.shape")) - 0.75f) < 1e-3f, "modulation zero-point offset moves the parameter");
    }

    // ---------------------------------------------------------------- Phase 2
    {
        // Amount 0 removes a section; Scatter 0 removes all of them
        Rig a; soloSection (a, 1); a.set ("c.s1.drive", 36); a.set ("c.s1.auto", 0); a.set ("c.amount", 0);
        auto sa = a.run (0.3, sine (220, 0.25f), true);
        double err = 0; for (size_t i = 2000; i < sa.outL.size(); ++i) err = std::max (err, (double) std::fabs (sa.outL[i] - 0.25f * std::sin (2.0f * kPi * 220.0f * (float) (i / 48000.0))));
        CHECK (err < 1e-3, "Corona Amount 0 passes the input untouched");

        // transients fire grains in Transients mode
        Rig t; soloSection (t, 0); t.set ("n.trigMode", 1); t.set ("n.size", 50);
        std::vector<float> hits (48000, 0.0f);
        auto clicks = [] (int n) { return (n % 12000) < 300 ? 0.8f * std::sin ((float) n * 0.3f) : 0.0f; };
        auto st = t.run (1.0, clicks, true);
        CHECK (st.rms > 0.005f && t.e->transientValue.load() >= 0.0f, "Nebula fires grains on input transients");
        Rig q; soloSection (q, 0); q.set ("n.trigMode", 1);
        auto sq = q.run (0.5, [] (int) { return 0.0f; });
        CHECK (sq.rms < 1e-6, "no transients: no grains in Transients mode");

        // global follower modulates a Corona control (cross-section)
        Rig f; soloSection (f, 1);
        ModMatrix m; ModEntry e; e.section = SecGlobal; e.source = 0; e.target = pidx ("c.s1.shape"); e.depth = 0.5f; m.add (e);
        f.e->matrix.write (m); f.set ("c.s1.shape", 0.2f);
        f.run (0.3, sine (200, 0.8f));
        CHECK (f.e->getCurrent (pidx ("c.s1.shape")) > 0.4f, "input follower drives a Corona control");

        // FX slot power switch bypasses the module
        Rig b; soloSection (b, 2); b.set ("p.A.fx1.type", 2); b.set ("p.A.fx1.p2", 0.0f); b.set ("p.A.fx1.on", 0);
        auto sb = b.run (0.3, sine (3000, 0.3f));
        CHECK (sb.rms > 0.15f, "a switched-off FX slot passes audio through");

        // a switched-off rhythm stays at zero
        Rig r; soloSection (r, 2); r.set ("p.r1.on", 0); r.run (0.3, sine (200));
        CHECK (std::fabs (r.e->rhythmValue[0].load()) < 1e-6f, "a switched-off rhythm does not move");
    }

    // ---------------------------------------------------------------- whole engine: every order, fuzzed settings
    {
        Rng rng (2024);
        bool ok = true;
        for (int it = 0; it < 60 && ok; ++it)
        {
            Rig r;
            for (int i = 0; i < T.size(); ++i)
            {
                const auto& d = T[i];
                if (d.id == "g.out" || d.id == "g.in") continue;
                r.e->setBase (i, d.fromNorm (rng.uni()));
            }
            r.set ("g.order", (float) (it % 6));
            ModMatrix m;
            for (int k = 0; k < 12; ++k) { ModEntry me; me.section = (int) (rng.uni() * 4) % 4; me.source = (int) (rng.uni() * 4); me.target = (int) (rng.uni() * (T.size() - 1)); me.depth = rng.bi(); me.bipolar = rng.uni() > 0.5f; m.add (me); }
            r.e->matrix.write (m);
            auto s = r.run (0.4, noise (0.7f), false, it % 2 == 0);
            if (! s.finite || s.peak > 4.0f) { ok = false; std::printf ("    fuzz iteration %d: finite=%d peak=%.2f\n", it, (int) s.finite, s.peak); }
        }
        CHECK (ok, "60 random full-engine settings: finite output, never above +12 dBFS");
    }

    // ---------------------------------------------------------------- Gravity Well + Shatter
    {
        Rig r; r.set ("g.gravity", 1); r.set ("g.gx", 0); r.set ("g.gy", -0.82f);
        r.run (0.05, sine (300));
        CHECK (r.e->gravityWeight[0].load() > 0.99f && r.e->gravityWeight[1].load() < 0.3f, "Gravity Well: planet on the Nebula star gives Nebula full intensity");

        Rig s; s.set ("g.shatter", 1); s.set ("p.r1.type", 1); s.set ("n.density", 0.5f);
        s.run (2.0, sine (300), false, true);
        CHECK (s.e->shatterFlash.load() > 0, "Shatter fires grain bursts on strong steps");
    }

    // ---------------------------------------------------------------- all 400 factory presets
    {
        const auto& list = presets::all();
        CHECK (list.size() == 400, "exactly 400 factory presets");
        std::set<std::string> names; bool unique = true;
        for (auto& p : list) unique = unique && names.insert (p.name).second;
        CHECK (unique, "preset names are unique");
        int bad = 0;
        const double sr = 48000;
        auto input = [sr] (int n)   // a chord plus a kick-like hit on every beat, about -12 dBFS
        {
            const float t = (float) (n / sr);
            const float chord = 0.08f * (std::sin (2 * kPi * 110 * t) + std::sin (2 * kPi * 165 * t) + std::sin (2 * kPi * 220 * t));
            const float bt = std::fmod (t, 0.5f);
            return chord + 0.4f * std::sin (2 * kPi * 60 * bt) * std::exp (-bt * 18.0f);
        };
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto& p = list[i];
            Rig r;
            for (auto& [id, v] : p.values) if (ParamTable::get().has (id)) r.set (id, v); else { std::printf ("    %s: unknown id %s\n", p.name.c_str(), id.c_str()); ++bad; }
            ModMatrix m;
            for (auto& md : p.mods) { if (std::fabs (md.depth) < 1e-4f) continue; ModEntry e; e.section = md.section; e.source = md.source; e.target = pidx (md.target); e.depth = clampf (md.depth, -1, 1); e.bipolar = md.bipolar; m.add (e); }
            r.e->matrix.write (m);
            for (auto& [ri, vals] : p.steps) { StepPattern sp; sp.v.fill (0); for (size_t k = 0; k < vals.size() && k < 32; ++k) sp.v[k] = vals[k]; r.e->patterns[ri].write (sp); }
            for (auto& [ei, shape] : p.envPresets) r.e->envShapes[ei].write (EnvShape::preset (shape));
            auto st = r.run (2.0, input, false, true);
            const float inRms = 0.16f;
            const bool ok = st.finite && st.peak < 3.0f && st.rms > inRms * 0.03f && st.rms < inRms * 4.0f;
            if (! ok) { ++bad; std::printf ("    preset %3zu %-28s [%s] peak %.2f rms %.3f finite %d\n", i, p.name.c_str(), p.category.c_str(), st.peak, st.rms, (int) st.finite); }
        }
        CHECK (bad == 0, "every factory preset is finite, audible and level-safe");
    }

    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
