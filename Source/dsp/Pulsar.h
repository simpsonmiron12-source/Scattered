#pragma once
// Scattered - PULSAR: the rhythm section.
// Signal flow (mirrors the documented Movement-style architecture):
//   input -> duplicated into engine A and engine B -> each engine: 4 FX slots in series -> volume, pan, mute
//   -> engines summed -> output -> section dry/wet
// Four rhythms (LFO, step sequencer or sidechain follower, with Flux) move the engines' parameters.
// Rhythms 1-2 drive engine A, rhythms 3-4 drive engine B. The XY pad's Y axis drives engine A, X drives engine B.
// All code is original to Scattered.

#include "FxUnits.h"
#include "Modulators.h"

namespace sc
{
class Pulsar
{
public:
    std::array<Rhythm, 4> rhythms { Rhythm (11), Rhythm (23), Rhythm (37), Rhythm (53) };

    Pulsar()
    {
        auto I = [] (const std::string& id) { return pidx (id); };
        iIn = I ("p.in"); iOut = I ("p.out"); iMix = I ("p.mix");
        const char* names[] { "A", "B" };
        for (int e = 0; e < 2; ++e)
        {
            const std::string p = std::string ("p.") + names[e];
            auto& E = eng[e];
            E.iOn = I (p + ".on"); E.iMute = I (p + ".mute"); E.iVol = I (p + ".vol"); E.iPan = I (p + ".pan");
            for (int s = 0; s < 4; ++s)
            {
                const std::string q = p + ".fx" + std::to_string (s + 1);
                E.slot[s].iType = I (q + ".type"); E.slot[s].iMix = I (q + ".mix"); E.slot[s].iOut = I (q + ".out"); E.slot[s].iOn = I (q + ".on");
                for (int k = 0; k < 6; ++k) E.slot[s].iP[k] = I (q + ".p" + std::to_string (k + 1));
            }
        }
        for (int r = 0; r < 4; ++r)
        {
            const std::string p = "p.r" + std::to_string (r + 1);
            auto& Q = rIdx[r];
            Q.type = I (p + ".type"); Q.shape = I (p + ".shape"); Q.rate = I (p + ".rate"); Q.phase = I (p + ".phase");
            Q.chaos = I (p + ".chaos"); Q.steps = I (p + ".steps"); Q.swing = I (p + ".swing"); Q.stepShape = I (p + ".stepShape");
            Q.atk = I (p + ".atk"); Q.rel = I (p + ".rel"); Q.gain = I (p + ".gain"); Q.offset = I (p + ".offset");
            Q.scMode = I (p + ".scMode"); Q.full = I (p + ".full"); Q.flux = I (p + ".flux"); Q.on = I (p + ".on");
        }
    }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (auto& E : eng)
        {
            for (auto& s : E.slot) s.unit.prepare (sr);
            E.bufL.assign ((size_t) maxBlock, 0.0f); E.bufR.assign ((size_t) maxBlock, 0.0f);
            E.gainL.prepare (sr, 15); E.gainR.prepare (sr, 15);
        }
        for (auto& r : rhythms) r.prepare (sr);
        dryL.assign ((size_t) maxBlock, 0.0f); dryR.assign ((size_t) maxBlock, 0.0f);
        gInS.prepare (sr, 20); gOutS.prepare (sr, 20); mixS.prepare (sr, 20);
        reset();
    }

    void reset()
    {
        for (auto& E : eng) for (auto& s : E.slot) s.unit.reset();
        for (auto& r : rhythms) r.reset();
    }

    // Advance the four rhythms by n samples using the (unmodulated) settings in v. Called before modulation is applied.
    void advanceRhythms (int n, const Transport& t, const float* v, const float* scL, const float* scR)
    {
        for (int r = 0; r < 4; ++r)
        {
            auto& R = rhythms[(size_t) r]; const auto& Q = rIdx[r];
            R.type = (int) v[Q.type]; R.lfoShape = (int) v[Q.shape]; R.rateDiv = (int) v[Q.rate]; R.phaseOffset = v[Q.phase];
            R.chaos = v[Q.chaos]; R.steps = (int) v[Q.steps]; R.swing = v[Q.swing]; R.stepShape = (int) v[Q.stepShape];
            R.atkMs = v[Q.atk]; R.relMs = v[Q.rel]; R.gainDb = v[Q.gain]; R.offsetMs = v[Q.offset]; R.scMode = (int) v[Q.scMode];
            R.fullRange = v[Q.full] >= 0.5f; R.flux = v[Q.flux];
        }
        // Flux pairs: 1 <-> 2 on engine A, 3 <-> 4 on engine B (each uses the partner's previous value)
        const float prev[4] { rhythms[0].value, rhythms[1].value, rhythms[2].value, rhythms[3].value };
        const int partner[4] { 1, 0, 3, 2 };
        for (int r = 0; r < 4; ++r)
        {
            auto& R = rhythms[(size_t) r];
            if (v[rIdx[r].on] < 0.5f) { R.value = 0.0f; R.stepTrigger = false; R.lastStep = -1; continue; }   // powered off: silent
            R.process (n, t, prev[partner[r]], scL, scR);
        }
    }

    void process (float* L, float* R, int n, const float* v, const Transport& t)
    {
        gInS.set (dbToGain (v[iIn])); gOutS.set (dbToGain (v[iOut])); mixS.set (v[iMix]);
        for (int i = 0; i < n; ++i)
        {
            dryL[(size_t) i] = L[i]; dryR[(size_t) i] = R[i];
            const float g = gInS.next(); L[i] *= g; R[i] *= g;
        }

        const auto& list = sectionFxList (SecPulsar);
        for (auto& E : eng)
        {
            const bool on = v[E.iOn] >= 0.5f, mute = v[E.iMute] >= 0.5f;
            std::copy (L, L + n, E.bufL.begin()); std::copy (R, R + n, E.bufR.begin());
            if (on)
                for (auto& s : E.slot)
                {
                    if (v[s.iOn] < 0.5f) continue;
                    const int type = list[(size_t) std::clamp ((int) v[s.iType], 0, (int) list.size() - 1)];
                    float pn[6]; for (int k = 0; k < 6; ++k) pn[k] = v[s.iP[k]];
                    s.unit.process (E.bufL.data(), E.bufR.data(), n, type, pn, v[s.iMix], v[s.iOut], t);
                }
            const float vol = mute ? 0.0f : dbToGain (v[E.iVol]);
            const float pan = clampf (v[E.iPan], -1, 1);
            E.gainL.set (vol * std::min (1.0f, 1.0f - pan)); E.gainR.set (vol * std::min (1.0f, 1.0f + pan));
            for (int i = 0; i < n; ++i) { E.bufL[(size_t) i] *= E.gainL.next(); E.bufR[(size_t) i] *= E.gainR.next(); }
            E.level = 0; for (int i = 0; i < n; ++i) E.level = std::max (E.level, std::max (std::fabs (E.bufL[(size_t) i]), std::fabs (E.bufR[(size_t) i])));
        }

        for (int i = 0; i < n; ++i)
        {
            const float go = gOutS.next(), m = mixS.next();
            const float l = (eng[0].bufL[(size_t) i] + eng[1].bufL[(size_t) i]) * go;
            const float r = (eng[0].bufR[(size_t) i] + eng[1].bufR[(size_t) i]) * go;
            L[i] = dryL[(size_t) i] + (l - dryL[(size_t) i]) * m;
            R[i] = dryR[(size_t) i] + (r - dryR[(size_t) i]) * m;
        }
    }

    float engineLevel (int e) const { return eng[(size_t) e].level; }

private:
    struct Slot { FxUnit unit; int iType = 0, iMix = 0, iOut = 0, iOn = 0; int iP[6] {}; };
    struct Engine
    {
        int iOn = 0, iMute = 0, iVol = 0, iPan = 0;
        std::array<Slot, 4> slot;
        std::vector<float> bufL, bufR;
        Smooth gainL, gainR;
        float level = 0;
    };
    struct RIdx { int type, shape, rate, phase, chaos, steps, swing, stepShape, atk, rel, gain, offset, scMode, full, flux, on; };

    double sr = 48000;
    std::array<Engine, 2> eng;
    std::array<RIdx, 4> rIdx {};
    std::vector<float> dryL, dryR;
    Smooth gInS, gOutS, mixS;
    int iIn, iOut, iMix;
};
} // namespace sc
