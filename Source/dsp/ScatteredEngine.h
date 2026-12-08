#pragma once
// Scattered - the whole effect: Nebula + Corona + Pulsar in a chosen order, their modulation, the Gravity Well and Shatter.
// Plain C++ so the tests can run it without JUCE.

#include "Nebula.h"
#include "Corona.h"
#include "Pulsar.h"

namespace sc
{
class ScatteredEngine
{
public:
    static constexpr int kSub = 32;            // modulation is evaluated every 32 samples
    enum EnvId { NebEnv1, NebEnv2, CorEnv1, CorEnv2 };

    // GUI -> audio hand-offs
    Handoff<EnvShape>    envShapes[4];
    Handoff<StepPattern> patterns[4];
    Handoff<ModMatrix>   matrix;

    // audio -> GUI read-outs
    std::atomic<float> envValue[4] {}, envPhase[4] {}, rhythmValue[4] {}, stageActivity[3] {}, engineLevel[2] {};
    std::atomic<float> outLevel { 0 }, gravityWeight[3] {}, lastGrainPan { 0 };
    std::atomic<int>   grainCount { 0 }, stepIndex[4] {};
    std::atomic<int>   shatterFlash { 0 };
    std::atomic<float> inLevel { 0 }, followValue { 0 }, transientValue { 0 }, globalSource[4] {};
    // Output spectrum feed for the GUI (mono, ring buffer; the GUI reads it loosely - a torn frame only affects the picture)
    static constexpr int kScope = 4096;
    std::array<float, kScope> scope {};
    std::atomic<int> scopeWrite { 0 };

    ScatteredEngine()
    {
        const auto& T = ParamTable::get();
        base.resize ((size_t) T.size()); cur.resize ((size_t) T.size()); delta.assign ((size_t) T.size(), 0.0f);
        touchedFlag.assign ((size_t) T.size(), 0);
        touched.reserve ((size_t) T.size());
        for (int i = 0; i < T.size(); ++i) base[(size_t) i] = cur[(size_t) i] = T[i].def;
        for (int e = 0; e < 4; ++e) envShapes[e].write (EnvShape::preset (e % 2 == 0 ? 0 : 1));
        iOrder = pidx ("g.order"); iNebOn = pidx ("g.nebOn"); iCorOn = pidx ("g.corOn"); iPulOn = pidx ("g.pulOn");
        iGravity = pidx ("g.gravity"); iGx = pidx ("g.gx"); iGy = pidx ("g.gy"); iShatter = pidx ("g.shatter");
        iIn = pidx ("g.in"); iOut = pidx ("g.out"); iMix = pidx ("g.mix");
        iNebMix = pidx ("n.mix"); iCorMix = pidx ("c.mix"); iPulMix = pidx ("p.mix");
        iNebAmt = pidx ("n.amount"); iCorAmt = pidx ("c.amount"); iPulAmt = pidx ("p.amount");
        iScatter = pidx ("g.scatter"); iFollowRel = pidx ("g.followRel"); iTransSens = pidx ("g.transSens"); iTrigMode = pidx ("n.trigMode");
        for (int e = 0; e < 4; ++e) iEnvOn[e] = pidx (std::string (e < 2 ? "n.env" : "c.env") + std::to_string (e % 2 + 1) + ".on");
        const char* envIds[] { "n.env1", "n.env2", "c.env1", "c.env2" };
        for (int e = 0; e < 4; ++e)
        {
            const std::string p = envIds[e];
            envIdx[e] = { pidx (p + ".rate"), pidx (p + ".sync"), pidx (p + ".div"), pidx (p + ".hum") };
        }
        iNebM1 = pidx ("n.macro1"); iNebM2 = pidx ("n.macro2"); iCorM1 = pidx ("c.macro1"); iCorM2 = pidx ("c.macro2");
        iXyX = pidx ("p.xyX"); iXyY = pidx ("p.xyY");
    }

    void setBase (int index, float plainValue) { base[(size_t) index] = plainValue; }
    float getCurrent (int index) const         { return cur[(size_t) index]; }   // audio thread view (for tests)

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        nebula.prepare (sr, kSub); corona.prepare (sr, kSub); pulsar.prepare (sr, kSub);
        dryL.assign ((size_t) kSub, 0.0f); dryR.assign ((size_t) kSub, 0.0f);
        gIn.prepare (sr, 20); gOut.prepare (sr, 20); gMix.prepare (sr, 20);
        gIn.reset (1); gOut.reset (1); gMix.reset (1);
        (void) maxBlock;
    }

    void reset() { nebula.reset(); corona.reset(); pulsar.reset(); for (auto& e : envs) e.reset(); }

    void process (float* L, float* R, int numSamples, const float* scL, const float* scR, Transport t)
    {
        for (int e = 0; e < 4; ++e) envShapes[e].pull (envs[e].shape);
        for (int r = 0; r < 4; ++r) patterns[r].pull (pulsar.rhythms[(size_t) r].pattern);
        matrix.pull (mods);

        const double ppqPerSample = t.bpm / 60.0 / t.sampleRate;
        for (int off = 0; off < numSamples; off += kSub)
        {
            const int n = std::min (kSub, numSamples - off);
            Transport ts = t; ts.ppq = t.ppq + off * ppqPerSample;
            processSub (L + off, R + off, n, scL ? scL + off : nullptr, scR ? scR + off : nullptr, ts);
        }
    }

    Nebula nebula;
    Corona corona;
    Pulsar pulsar;

private:
    void processSub (float* L, float* R, int n, const float* scL, const float* scR, const Transport& t)
    {
        // ------------------------------------------------ 0. listen to the input: follower + transient detector
        {
            follower.set (sr, 5.0f, base[(size_t) iFollowRel]);
            fastEnv.set (sr, 0.5f, 25.0f); slowEnv.set (sr, 12.0f, 250.0f);
            const float sens = base[(size_t) iTransSens];
            const float ratio = 1.25f + (1.0f - sens) * 3.0f, floor = 0.002f + (1.0f - sens) * 0.03f;
            const float decay = std::exp (-1.0f / (float) (sr * 0.12));
            transientOnset = false;
            float peak = 0;
            for (int i = 0; i < n; ++i)
            {
                const float x = std::max (std::fabs (L[i]), std::fabs (R[i]));
                peak = std::max (peak, x);
                follower.process (x);
                const float f = fastEnv.process (x), sl = slowEnv.process (x);
                transient *= decay;
                if (refractory > 0) --refractory;
                else if (f > sl * ratio && f > floor) { transient = 1.0f; transientOnset = true; refractory = (int) (sr * 0.06); }
            }
            inLevel.store (std::max (peak, inLevel.load() * 0.97f));
            followValue.store (clampf (follower.env * 2.0f, 0.0f, 1.0f));
            transientValue.store (transient);
        }

        // ------------------------------------------------ 1. advance the modulation sources
        for (int e = 0; e < 4; ++e)
        {
            const auto& q = envIdx[e];
            envValue[e].store (envs[e].advance (n, t, base[(size_t) q.rate], base[(size_t) q.sync] >= 0.5f, (int) base[(size_t) q.div], base[(size_t) q.hum]));
            envPhase[e].store ((float) envs[e].phase);
        }
        pulsar.advanceRhythms (n, t, base.data(), scL, scR);
        for (int r = 0; r < 4; ++r) { rhythmValue[r].store (pulsar.rhythms[(size_t) r].value); stepIndex[r].store (pulsar.rhythms[(size_t) r].lastStep); }

        gsrc[0] = clampf (follower.env * 2.0f, 0.0f, 1.0f);
        gsrc[1] = transient;
        gsrc[2] = base[(size_t) iScatter];
        gsrc[3] = clampf ((float) nebula.activeGrains() / 32.0f, 0.0f, 1.0f);
        for (int k = 0; k < 4; ++k) globalSource[k].store (gsrc[k]);

        // ------------------------------------------------ 2. apply the modulation matrix
        for (int i : touched) { delta[(size_t) i] = 0; touchedFlag[(size_t) i] = 0; }
        touched.clear();
        std::copy (base.begin(), base.end(), cur.begin());
        for (int k = 0; k < mods.n; ++k)
        {
            const auto& m = mods.e[(size_t) k];
            if (m.target < 0 || m.target >= (int) base.size()) continue;
            float v = 0; bool unipolar = true;
            if (m.section == SecGlobal)
            {
                v = gsrc[std::clamp (m.source, 0, 3)];
            }
            else if (m.section == SecNebula || m.section == SecCorona)
            {
                const bool neb = m.section == SecNebula;
                if (m.source <= 1 && base[(size_t) iEnvOn[(neb ? 0 : 2) + m.source]] < 0.5f) continue;   // envelope switched off
                switch (m.source)
                {
                    case 0:  v = envs[neb ? 0 : 2].value; break;
                    case 1:  v = envs[neb ? 1 : 3].value; break;
                    case 2:  v = base[(size_t) (neb ? iNebM1 : iCorM1)]; break;
                    default: v = base[(size_t) (neb ? iNebM2 : iCorM2)]; break;
                }
            }
            else
            {
                if (m.source <= 3)
                {
                    const auto& R = pulsar.rhythms[(size_t) m.source];
                    v = R.value;
                    unipolar = R.type == Rhythm::Step;     // LFO and sidechain carry their own polarity
                }
                else v = base[(size_t) (m.source == 4 ? iXyX : iXyY)];
            }
            if (unipolar && m.bipolar) v = v * 2.0f - 1.0f;
            delta[(size_t) m.target] += m.depth * v + m.offset;
            if (! touchedFlag[(size_t) m.target]) { touchedFlag[(size_t) m.target] = 1; touched.push_back (m.target); }
        }
        const auto& T = ParamTable::get();
        for (int i : touched)
        {
            const auto& d = T[i];
            cur[(size_t) i] = d.fromNorm (d.toNorm (base[(size_t) i]) + delta[(size_t) i]);
        }

        // ------------------------------------------------ 3. Gravity Well: the planet's distance to each star sets each section's intensity
        float wts[3] { 1, 1, 1 };
        if (cur[(size_t) iGravity] >= 0.5f)
        {
            const float px = cur[(size_t) iGx], py = cur[(size_t) iGy];
            const float ang[3] { -kPi * 0.5f, kPi / 6.0f, kPi * 5.0f / 6.0f };   // Nebula top, Corona (Supernova) lower right, Pulsar lower left
            float mx = 1.0e-3f;
            for (int k = 0; k < 3; ++k)
            {
                const float dx = px - std::cos (ang[k]) * 0.82f, dy = py - std::sin (ang[k]) * 0.82f;
                wts[k] = clampf (1.0f - std::sqrt (dx * dx + dy * dy) / 1.25f, 0.0f, 1.0f);
                mx = std::max (mx, wts[k]);
            }
            for (auto& w : wts) w /= mx;
            cur[(size_t) iNebMix] *= wts[0]; cur[(size_t) iCorMix] *= wts[1]; cur[(size_t) iPulMix] *= wts[2];
        }
        for (int k = 0; k < 3; ++k) gravityWeight[k].store (wts[k]);
        // Amount knobs and the master Scatter knob bring whole sections in and out (applied to each section's dry/wet)
        const float sct = cur[(size_t) iScatter];
        cur[(size_t) iNebMix] *= cur[(size_t) iNebAmt] * sct;
        cur[(size_t) iCorMix] *= cur[(size_t) iCorAmt] * sct;
        cur[(size_t) iPulMix] *= cur[(size_t) iPulAmt] * sct;

        // Nebula trigger modes: grains on input transients, or on Pulsar steps
        const int trig = (int) cur[(size_t) iTrigMode];
        if (trig == 1 && transientOnset) nebula.externalTrigger();
        if (trig == 2) for (auto& R : pulsar.rhythms) if (R.stepTrigger) { nebula.externalTrigger(); break; }

        // ------------------------------------------------ 4. Shatter: strong Pulsar steps fire grain bursts into Nebula
        const float shatter = cur[(size_t) iShatter];
        if (shatter > 0.001f)
            for (auto& R : pulsar.rhythms)
                if (R.stepTrigger) { nebula.burst (std::max (1, (int) std::round (shatter * 8.0f * R.stepTriggerValue))); shatterFlash.fetch_add (1); }

        // ------------------------------------------------ 5. audio
        gIn.set (dbToGain (cur[(size_t) iIn])); gOut.set (dbToGain (cur[(size_t) iOut])); gMix.set (cur[(size_t) iMix]);
        for (int i = 0; i < n; ++i)
        {
            dryL[(size_t) i] = L[i]; dryR[(size_t) i] = R[i];
            const float g = gIn.next(); L[i] *= g; R[i] *= g;
        }
        static const int orders[6][3] { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 } };
        const int o = std::clamp ((int) cur[(size_t) iOrder], 0, 5);
        for (int k = 0; k < 3; ++k)
        {
            switch (orders[o][k])
            {
                case 0: if (cur[(size_t) iNebOn] >= 0.5f) nebula.process (L, R, n, cur.data(), t); break;
                case 1: if (cur[(size_t) iCorOn] >= 0.5f) corona.process (L, R, n, cur.data(), t); break;
                default: if (cur[(size_t) iPulOn] >= 0.5f) pulsar.process (L, R, n, cur.data(), t); break;
            }
        }
        float peak = 0;
        for (int i = 0; i < n; ++i)
        {
            const float m = gMix.next(), go = gOut.next();
            float l = (dryL[(size_t) i] + (L[i] - dryL[(size_t) i]) * m) * go;
            float r = (dryR[(size_t) i] + (R[i] - dryR[(size_t) i]) * m) * go;
            if (! std::isfinite (l)) l = 0;
            if (! std::isfinite (r)) r = 0;
            l = clampf (l, -4.0f, 4.0f); r = clampf (r, -4.0f, 4.0f);        // safety: never louder than +12 dBFS
            L[i] = l; R[i] = r;
            peak = std::max (peak, std::max (std::fabs (l), std::fabs (r)));
            const int w = scopeWrite.load (std::memory_order_relaxed);
            scope[(size_t) w] = 0.5f * (l + r);
            scopeWrite.store ((w + 1) & (kScope - 1), std::memory_order_relaxed);
        }
        outLevel.store (std::max (peak, outLevel.load() * 0.97f));
        for (int s = 0; s < 3; ++s) stageActivity[s].store (corona.stageActivity (s));
        for (int e = 0; e < 2; ++e) engineLevel[e].store (pulsar.engineLevel (e));
        grainCount.store (nebula.activeGrains());
        lastGrainPan.store (nebula.lastGrainPan);
    }

    struct EnvIdx { int rate, sync, div, hum; };

    double sr = 48000;
    std::vector<float> base, cur, delta, dryL, dryR;
    std::vector<char> touchedFlag;
    std::vector<int> touched;
    LoopEnvelope envs[4];
    ModMatrix mods;
    EnvIdx envIdx[4] {};
    Smooth gIn, gOut, gMix;
    EnvFollower follower, fastEnv, slowEnv;
    float transient = 0, gsrc[4] {};
    int refractory = 0;
    bool transientOnset = false;
    int iNebAmt, iCorAmt, iPulAmt, iScatter, iFollowRel, iTransSens, iTrigMode, iEnvOn[4] {};
    int iOrder, iNebOn, iCorOn, iPulOn, iGravity, iGx, iGy, iShatter, iIn, iOut, iMix, iNebMix, iCorMix, iPulMix,
        iNebM1, iNebM2, iCorM1, iCorM2, iXyX, iXyY;
};
} // namespace sc
