#pragma once
// Scattered - CORONA: the three-stage distortion section.
// Signal flow (mirrors the documented Thermal-style architecture):
//   input -> 3 parallel stages, each: [band split HP/LP] -> drive -> 1 of 19 distortions (shape, AM depth/frequency,
//   zero-crossing clip, feedback delay with input follow) -> auto gain -> stage FX -> [refilter] -> sides + width -> level
//   -> sum -> tone shelves (500 Hz / 5 kHz) -> FX A -> FX B -> master (HP, LP, compressor) -> output -> section dry/wet
// The stages are parallel paths with their own filters (ranges may overlap), not a crossover. All code is original.

#include "FxUnits.h"

namespace sc
{
class Corona
{
public:
    Corona()
    {
        auto I = [] (const std::string& id) { return pidx (id); };
        iIn = I ("c.in"); iOut = I ("c.out"); iMix = I ("c.mix"); iToneLo = I ("c.toneLo"); iToneHi = I ("c.toneHi");
        iHp = I ("c.hp"); iLp = I ("c.lp"); iComp = I ("c.comp");
        for (int s = 0; s < 3; ++s)
        {
            const std::string p = "c.s" + std::to_string (s + 1);
            auto& S = st[s];
            S.iOn = I (p + ".on"); S.iSolo = I (p + ".solo"); S.iLevel = I (p + ".level"); S.iSplit = I (p + ".split");
            S.iLow = I (p + ".low"); S.iHigh = I (p + ".high"); S.iRefilter = I (p + ".refilter"); S.iDrive = I (p + ".drive");
            S.iAuto = I (p + ".auto"); S.iDOut = I (p + ".dOut"); S.iType = I (p + ".type"); S.iShape = I (p + ".shape");
            S.iDepth = I (p + ".depth"); S.iFreq = I (p + ".freq"); S.iClip = I (p + ".clip"); S.iFbTime = I (p + ".fbTime");
            S.iFbSync = I (p + ".fbSync"); S.iFbDiv = I (p + ".fbDiv"); S.iFb = I (p + ".fb"); S.iFollow = I (p + ".follow");
            S.iRel = I (p + ".rel"); S.iSides = I (p + ".sides"); S.iWidth = I (p + ".width");
            setupSlot (S.fx, p + ".fx");
        }
        setupSlot (fxA, "c.fxA"); setupSlot (fxB, "c.fxB");
    }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (auto& S : st)
        {
            for (auto& d : S.fbDl) d.prepare ((int) (sr * 1.1));
            for (auto& d : S.haas) d.prepare ((int) (sr * 0.03));
            S.fx.unit.prepare (sr);
            S.bufL.assign ((size_t) maxBlock, 0.0f); S.bufR.assign ((size_t) maxBlock, 0.0f);
            S.levelS.prepare (sr, 20);
        }
        fxA.unit.prepare (sr); fxB.unit.prepare (sr);
        dryL.assign ((size_t) maxBlock, 0.0f); dryR.assign ((size_t) maxBlock, 0.0f);
        comp.prepare (sr);
        gInS.prepare (sr, 20); gOutS.prepare (sr, 20); mixS.prepare (sr, 20);
        reset();
    }

    void reset()
    {
        for (auto& S : st)
        {
            for (auto& d : S.fbDl) d.clear();
            for (auto& d : S.haas) d.clear();
            for (int c = 0; c < 2; ++c) { S.hp[c].reset(); S.lp[c].reset(); S.rhp[c].reset(); S.rlp[c].reset(); S.dc[c].reset(); S.ch[c] = {}; }
            S.fx.unit.reset(); S.follow.reset(); S.amPhase = 0; S.inPow = S.outPow = 1.0e-4f;
        }
        fxA.unit.reset(); fxB.unit.reset();
        for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); mHp[c].reset(); mLp[c].reset(); }
    }

    // Transfer curve of one algorithm, for the GUI display (stateless algorithms only show their static curve).
    static float curve (int type, float u, float shape)
    {
        ChanState cs; Rng r;
        return distort (type, u, shape, cs, r);
    }

    void process (float* L, float* R, int n, const float* v, const Transport& t)
    {
        gInS.set (dbToGain (v[iIn])); gOutS.set (dbToGain (v[iOut])); mixS.set (v[iMix]);
        for (int c = 0; c < 2; ++c)
        {
            lo[c].set (Biquad::LowShelf, sr, 500.0f, 0.7071f, v[iToneLo]);
            hi[c].set (Biquad::HighShelf, sr, 5000.0f, 0.7071f, v[iToneHi]);
            mHp[c].set (Biquad::HP, sr, v[iHp], 0.7071f);
            mLp[c].set (Biquad::LP, sr, std::min (v[iLp], (float) sr * 0.45f), 0.7071f);
        }
        const float compAmt = v[iComp];
        comp.set (-compAmt * 30.0f, 1.0f + compAmt * 5.0f, 5.0f, 100.0f, compAmt * 8.0f);

        bool anySolo = false;
        for (auto& S : st) anySolo = anySolo || (v[S.iSolo] >= 0.5f && v[S.iOn] >= 0.5f);

        for (int i = 0; i < n; ++i)
        {
            dryL[(size_t) i] = L[i]; dryR[(size_t) i] = R[i];
            const float g = gInS.next(); L[i] *= g; R[i] *= g;
        }

        // ---- the three stages, each from the same input
        for (auto& S : st)
        {
            const bool on = v[S.iOn] >= 0.5f && (! anySolo || v[S.iSolo] >= 0.5f);
            S.levelS.set (on ? dbToGain (v[S.iLevel]) : 0.0f);
            if (! on && S.levelS.v < 1.0e-4f) { S.active = false; continue; }
            S.active = true;
            processStage (S, L, R, n, v, t);
        }

        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            for (auto& S : st) if (S.active) { l += S.bufL[(size_t) i]; r += S.bufR[(size_t) i]; }
            L[i] = hi[0].process (lo[0].process (l));
            R[i] = hi[1].process (lo[1].process (r));
        }

        runSlot (fxA, L, R, n, v, t);
        runSlot (fxB, L, R, n, v, t);

        for (int i = 0; i < n; ++i)
        {
            float l = mLp[0].process (mHp[0].process (L[i])), r = mLp[1].process (mHp[1].process (R[i]));
            if (compAmt > 0.001f) comp.process (l, r);
            const float go = gOutS.next(), m = mixS.next();
            l *= go; r *= go;
            L[i] = dryL[(size_t) i] + (l - dryL[(size_t) i]) * m;
            R[i] = dryR[(size_t) i] + (r - dryR[(size_t) i]) * m;
        }
    }

    // GUI meters: how hard each stage is working (0..1)
    float stageActivity (int s) const { return clampf (st[(size_t) s].outPow * 4.0f, 0.0f, 1.0f); }

private:
    struct ChanState { float hold = 0; int holdCount = 0; float tape = 0; };
    struct Slot { FxUnit unit; int iType = 0, iMix = 0, iOut = 0, iOn = 0; int iP[6] {}; };
    struct Stage
    {
        int iOn, iSolo, iLevel, iSplit, iLow, iHigh, iRefilter, iDrive, iAuto, iDOut, iType, iShape, iDepth, iFreq, iClip,
            iFbTime, iFbSync, iFbDiv, iFb, iFollow, iRel, iSides, iWidth;
        Filter24 hp[2], lp[2], rhp[2], rlp[2];
        Biquad dc[2];
        DelayLine fbDl[2], haas[2];
        EnvFollower follow;
        ChanState ch[2];
        float amPhase = 0, inPow = 1.0e-4f, outPow = 1.0e-4f;
        Slot fx;
        Smooth levelS;
        std::vector<float> bufL, bufR;
        bool active = true;
    };

    static void setupSlot (Slot& s, const std::string& p)
    {
        s.iType = pidx (p + ".type"); s.iMix = pidx (p + ".mix"); s.iOut = pidx (p + ".out"); s.iOn = pidx (p + ".on");
        for (int k = 0; k < 6; ++k) s.iP[k] = pidx (p + ".p" + std::to_string (k + 1));
    }
    static void runSlot (Slot& s, float* L, float* R, int n, const float* v, const Transport& t)
    {
        if (v[s.iOn] < 0.5f) return;
        const auto& list = sectionFxList (SecCorona);
        const int type = list[(size_t) std::clamp ((int) v[s.iType], 0, (int) list.size() - 1)];
        float pn[6]; for (int k = 0; k < 6; ++k) pn[k] = v[s.iP[k]];
        s.unit.process (L, R, n, type, pn, v[s.iMix], v[s.iOut], t);
    }

    // The 19 algorithms. u is the driven input, s the SHAPE control (0..1).
    static float distort (int type, float u, float s, ChanState& cs, Rng& rng)
    {
        switch (type)
        {
            case 0:  return std::tanh (u * (1.0f + 3.0f * s));                                                   // Soft Clip
            case 1:  { const float c = 1.0f - s * 0.7f; return clampf (u, -c, c) / c; }                         // Hard Clip
            case 2:  { const float b = s * 0.35f; return std::tanh (u + b) - std::tanh (b); }                   // Tube (asymmetric)
            case 3:  { const float y = std::atan (u * (1.0f + 2.0f * s)) * 0.6366f; cs.tape += (y - cs.tape) * (0.6f - 0.4f * s); return cs.tape; } // Tape
            case 4:  return u > 0 ? 1.0f - std::exp (-u * (1.0f + s)) : -(1.0f - std::exp (u * (0.3f + s))) * 0.6f; // Diode
            case 5:  { const float a = std::fabs (u); if (a < 0.015f * s) return 0.0f; return (u > 0 ? 1.0f : -1.0f) * (1.0f - std::exp (-a * (2.0f + 8.0f * s))); } // Fuzz
            case 6:  { const float th = 1.0f - s * 0.6f; float y = u; for (int k = 0; k < 8 && std::fabs (y) > th; ++k) y = y > th ? 2 * th - y : -2 * th - y; return clampf (y / th, -1, 1); } // Foldback
            case 7:  return std::sin (u * (1.0f + s * 4.0f) * kPi * 0.5f);                                       // Sine Fold
            case 8:  { const float tt = (u * (1.0f + 3.0f * s) + 1.0f) * 0.25f; return 4.0f * std::fabs (tt - std::floor (tt + 0.5f)) - 1.0f; } // Triangle Fold
            case 9:  { const float y = std::tanh (u); return lerp (y, std::fabs (y), 0.5f + 0.5f * s); }       // Full Rectify
            case 10: { const float y = std::tanh (u); return y >= 0 ? y : y * (1.0f - s); }                    // Half Rectify
            case 11: { const float q = std::pow (2.0f, 15.0f - s * 14.0f); return std::round (std::tanh (u) * q) / q; } // Bit Crush
            case 12: { if (--cs.holdCount <= 0) { cs.hold = std::tanh (u); cs.holdCount = 1 + (int) (s * 63.0f); } return cs.hold; } // Sample Crush
            case 13: { const float w = clampf (u, -1, 1); return std::sin (kPi * 0.5f * (w + s * 0.5f * std::sin (kPi * w))); }   // Phase Bend
            case 14: { const float x = std::tanh (u); return (1.0f - s) * x + s * (4.0f * x * x * x - 3.0f * x); } // Odd Harmonic (Chebyshev T3)
            case 15: { const float x = std::tanh (u); return x + s * 0.7f * (2.0f * x * x - 1.0f); }           // Even Harmonic (Chebyshev T2)
            case 16: { const float k = 1.0f + s * 12.0f; return u / std::pow (1.0f + std::pow (std::fabs (u), k), 1.0f / k); } // Sigmoid Morph
            case 17: { const float x = std::tanh (u); return (x >= 0 ? 1.0f : -1.0f) * std::pow (std::fabs (x), 1.0f / (1.0f + s * 4.0f)); } // Squash
            default: return clampf (u + rng.bi() * s * std::fabs (u) * 2.0f, -1.0f, 1.0f);                    // Splatter
        }
    }

    void processStage (Stage& S, const float* L, const float* R, int n, const float* v, const Transport& t)
    {
        const bool split = v[S.iSplit] >= 0.5f, refilter = v[S.iRefilter] >= 0.5f, autoG = v[S.iAuto] >= 0.5f, follow = v[S.iFollow] >= 0.5f;
        const float driveG = dbToGain (v[S.iDrive]), outG = dbToGain (v[S.iDOut]);
        const int type = std::clamp ((int) v[S.iType], 0, 18);
        const float shape = v[S.iShape], depth = v[S.iDepth], freq = v[S.iFreq], clip = v[S.iClip] * 0.5f, fb = v[S.iFb];
        const float fbSamples = (v[S.iFbSync] >= 0.5f ? (float) std::min (1.0, divisionSeconds ((int) v[S.iFbDiv], t.bpm)) : v[S.iFbTime] * 0.001f) * (float) sr;
        const float lowF = v[S.iLow], highF = std::max (v[S.iLow] + 10.0f, v[S.iHigh]);
        for (int c = 0; c < 2; ++c)
        {
            S.hp[c].set (true, sr, lowF); S.lp[c].set (false, sr, std::min (highF, (float) sr * 0.45f));
            S.rhp[c].set (true, sr, lowF); S.rlp[c].set (false, sr, std::min (highF, (float) sr * 0.45f));
            S.dc[c].set (Biquad::HP, sr, 12.0f, 0.7071f);
        }
        S.follow.set (sr, 2.0f, v[S.iRel]);
        const float powCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.3));
        const float sideG = 1.0f + v[S.iSides];
        const float width = v[S.iWidth];

        for (int i = 0; i < n; ++i)
        {
            float x[2] { L[i], R[i] };
            if (split) for (int c = 0; c < 2; ++c) x[c] = S.lp[c].process (S.hp[c].process (x[c]));

            const float env = S.follow.process (std::max (std::fabs (x[0]), std::fabs (x[1])));
            const float fbAmt = follow ? fb * clampf (env * 4.0f, 0.0f, 1.0f) : fb;
            S.amPhase = fracf (S.amPhase + freq / (float) sr);
            const float am = 1.0f - depth * (0.5f - 0.5f * std::cos (kTwoPi * S.amPhase));

            float y[2];
            for (int c = 0; c < 2; ++c)
            {
                const float delayed = S.fbDl[c].read (fbSamples);
                float d = distort (type, (x[c] + delayed * fbAmt) * driveG, shape, S.ch[c], rng);
                if (clip > 0.0f) { const float a = std::fabs (d); d = a < clip ? 0.0f : (d > 0 ? 1.0f : -1.0f) * (a - clip) / (1.0f - clip); }
                d = S.dc[c].process (d) * am;
                S.fbDl[c].push (clampf (d, -1.5f, 1.5f));
                y[c] = d;
            }
            // automatic gain compensation: match the stage's output level to its input level
            S.inPow  += ((x[0] * x[0] + x[1] * x[1]) * 0.5f - S.inPow) * powCoef;
            S.outPow += ((y[0] * y[0] + y[1] * y[1]) * 0.5f - S.outPow) * powCoef;
            const float ag = autoG ? clampf (std::sqrt ((S.inPow + 1.0e-9f) / (S.outPow + 1.0e-9f)), 0.063f, 4.0f) : 1.0f;
            S.bufL[(size_t) i] = y[0] * ag * outG;
            S.bufR[(size_t) i] = y[1] * ag * outG;
        }

        runSlot (S.fx, S.bufL.data(), S.bufR.data(), n, v, t);

        for (int i = 0; i < n; ++i)
        {
            float l = S.bufL[(size_t) i], r = S.bufR[(size_t) i];
            if (refilter) { l = S.rlp[0].process (S.rhp[0].process (l)); r = S.rlp[1].process (S.rhp[1].process (r)); }
            const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * sideG;
            l = m + sd; r = m - sd;
            S.haas[0].push (l); S.haas[1].push (r);
            if (width > 0.0f) r = lerp (r, S.haas[1].read (0.012f * (float) sr), width);
            const float lv = S.levelS.next();
            S.bufL[(size_t) i] = l * lv; S.bufR[(size_t) i] = r * lv;
        }
    }

    double sr = 48000;
    std::array<Stage, 3> st;
    Slot fxA, fxB;
    Biquad lo[2], hi[2], mHp[2], mLp[2];
    Compressor comp;
    std::vector<float> dryL, dryR;
    Smooth gInS, gOutS, mixS;
    Rng rng { 0xC0C0Au };
    int iIn, iOut, iMix, iToneLo, iToneHi, iHp, iLp, iComp;
};
} // namespace sc
