#pragma once
// Scattered - NEBULA: the granular section.
// Signal flow (mirrors the documented Portal-style architecture):
//   input -> [audio buffer, with optional slowed STRETCH playhead + RETRIGGER] -> granulator (density, offset, size, count,
//   pitch + scale, pan, shape, per-grain random "diamonds", reverse) -> grain delay that feeds back into the buffer
//   -> granulator dry/wet -> FX 1 -> FX 2 -> master (HP, LP, compressor) -> output -> section dry/wet
// All code is original to Scattered.

#include "FxUnits.h"

namespace sc
{
class Nebula
{
public:
    static constexpr int kMaxGrains = 160;

    Nebula()
    {
        auto I = [] (const char* id) { return pidx (id); };
        iIn = I ("n.in"); iOut = I ("n.out"); iMix = I ("n.mix"); iRev = I ("n.reverse");
        iStretch = I ("n.stretch"); iSpeed = I ("n.speed"); iSpeedSync = I ("n.speedSync"); iRetrig = I ("n.retrig");
        iTime = I ("n.time"); iTimeSync = I ("n.timeSync"); iTimeDiv = I ("n.timeDiv"); iFb = I ("n.fb"); iFbHp = I ("n.fbHp"); iFbLp = I ("n.fbLp");
        iDens = I ("n.density"); iDensSync = I ("n.densSync"); iDensDiv = I ("n.densDiv"); iDensRnd = I ("n.densRnd");
        iOffset = I ("n.offset"); iOffsetLock = I ("n.offsetLock"); iSize = I ("n.size"); iSizeLock = I ("n.sizeLock"); iSizeRnd = I ("n.sizeRnd");
        iCount = I ("n.count"); iPitch = I ("n.pitch"); iScale = I ("n.scale"); iPitchRnd = I ("n.pitchRnd"); iPan = I ("n.pan"); iPanRnd = I ("n.panRnd");
        iShape = I ("n.shape"); iGMix = I ("n.gMix"); iTrigMode = I ("n.trigMode"); iDelayOn = I ("n.delayOn"); iHp = I ("n.hp"); iLp = I ("n.lp"); iComp = I ("n.comp");
        for (int s = 0; s < 2; ++s)
        {
            const std::string p = s == 0 ? "n.fx1" : "n.fx2";
            fx[s].iType = I ((p + ".type").c_str()); fx[s].iMix = I ((p + ".mix").c_str()); fx[s].iOut = I ((p + ".out").c_str());
            fx[s].iOn = I ((p + ".on").c_str());
            for (int k = 0; k < 6; ++k) fx[s].iP[k] = I ((p + ".p" + std::to_string (k + 1)).c_str());
        }
    }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        bufLen = (int) (sr * 20.0);
        if (winTable.empty()) buildWindowTable();
        bufL.assign ((size_t) bufLen, 0.0f); bufR.assign ((size_t) bufLen, 0.0f);
        for (auto& d : gdl) d.prepare ((int) (sr * 2.1));
        for (auto& f : fx) f.unit.prepare (sr);
        dryL.assign ((size_t) maxBlock, 0.0f); dryR.assign ((size_t) maxBlock, 0.0f);
        comp.prepare (sr);
        gInS.prepare (sr, 20); gOutS.prepare (sr, 20); mixS.prepare (sr, 20); gmixS.prepare (sr, 20);
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f);
        w = 0; wi = 0; playhead = 0; timer = 0; nextInterval = 0;
        for (auto& g : grains) g.active = false;
        nActive = 0;
        for (auto& d : gdl) d.clear();
        for (auto& f : fx) f.unit.reset();
        for (int c = 0; c < 2; ++c) { fbHp[c].reset(); fbLp[c].reset(); mHp[c].reset(); mLp[c].reset(); }
        lastRetrigSlot = -1;
    }

    // Spawn n grains right now (Shatter: Pulsar steps fire bursts into the cloud).
    void burst (int n) { pendingBurst += n; }
    // Trigger modes other than Free: the engine sets this when a transient or Pulsar step lands in the sub-block.
    void externalTrigger() { pendingTrigger = true; }

    int activeGrains() const { return nActive; }
    float lastGrainPan = 0.0f;   // for the GUI particle display

    void process (float* L, float* R, int n, const float* v, const Transport& t)
    {
        // ------------------------------------------------ parameters for this sub-block
        gInS.set (dbToGain (v[iIn])); gOutS.set (dbToGain (v[iOut])); mixS.set (v[iMix]); gmixS.set (v[iGMix]);
        reverse = v[iRev] >= 0.5f;
        trigMode = (int) v[iTrigMode];
        if (trigMode == 0) pendingTrigger = false;
        const bool stretch = v[iStretch] >= 0.5f;
        float speed = v[iSpeed];
        if (v[iSpeedSync] >= 0.5f)
        {
            static const float snaps[] { 1.0f, 0.5f, 1.0f / 3, 0.25f, 1.0f / 6, 0.125f, 1.0f / 16 };
            float best = 1; for (float s : snaps) if (std::fabs (s - speed) < std::fabs (best - speed)) best = s;
            speed = best;
        }
        if (! stretch) speed = 1.0f;

        const double nominalInterval = v[iDensSync] >= 0.5f ? divisionSeconds ((int) v[iDensDiv], t.bpm) : 1.0 / std::max (0.1f, v[iDens]);
        const int sizeLock = (int) v[iSizeLock], offLock = (int) v[iOffsetLock];
        const float sizeSec = sizeLock > 0 ? (float) nominalInterval * ratioLockValue (sizeLock) : v[iSize] * 0.001f;
        const float offSec  = offLock  > 0 ? (float) nominalInterval * ratioLockValue (offLock)  : v[iOffset] * 0.001f;
        const int count = std::clamp ((int) v[iCount], 1, 16);
        const float delaySamples = (v[iTimeSync] >= 0.5f ? (float) divisionSeconds ((int) v[iTimeDiv], t.bpm) : v[iTime] * 0.001f) * (float) sr;
        const bool delayOn = delaySamples >= 1.0f && v[iDelayOn] >= 0.5f;
        const float fb = v[iFb];
        for (int c = 0; c < 2; ++c)
        {
            fbHp[c].set (Biquad::HP, sr, v[iFbHp], 0.7071f); fbLp[c].set (Biquad::LP, sr, std::min (v[iFbLp], (float) sr * 0.45f), 0.7071f);
            mHp[c].set (Biquad::HP, sr, v[iHp], 0.7071f);    mLp[c].set (Biquad::LP, sr, std::min (v[iLp], (float) sr * 0.45f), 0.7071f);
        }
        const float compAmt = v[iComp];
        comp.set (-compAmt * 30.0f, 1.0f + compAmt * 5.0f, 8.0f, 120.0f, compAmt * 8.0f);
        const double overlap = count * std::max (0.0005, (double) sizeSec) / std::max (1.0e-4, nominalInterval);
        const float norm = 1.0f / std::sqrt ((float) std::max (1.0, overlap));

        // Retrigger: jump the stretched playhead back to "now" on each division
        const int retrig = (int) v[iRetrig];      // 0 = off, else division index + 1
        bool retrigNow = false;
        if (stretch && retrig > 0)
        {
            const double beats = divisionBeats (retrig - 1);
            const double now = t.playing ? t.ppq : freeBeats;
            const long long slot = (long long) std::floor (now / beats);
            if (slot != lastRetrigSlot) { lastRetrigSlot = slot; retrigNow = true; }
        }
        freeBeats += n / sr * t.bpm / 60.0;
        if (retrigNow) playhead = (double) w;

        // ------------------------------------------------ per sample
        for (int i = 0; i < n; ++i)
        {
            const float gi = gInS.next();
            const float inL = L[i] * gi, inR = R[i] * gi;
            dryL[(size_t) i] = L[i]; dryR[(size_t) i] = R[i];

            // grain delay output (granulator output delayed), fed back into the buffer
            const float dOutL = delayOn ? gdl[0].read (delaySamples) : 0.0f;
            const float dOutR = delayOn ? gdl[1].read (delaySamples) : 0.0f;
            const float fbL = fbLp[0].process (fbHp[0].process (dOutL)) * fb;
            const float fbR = fbLp[1].process (fbHp[1].process (dOutR)) * fb;
            const float wl = softLimit (inL + fbL), wr = softLimit (inR + fbR);
            bufL[(size_t) wi] = wl; bufR[(size_t) wi] = wr;
            ++w; if (++wi >= bufLen) wi = 0;

            // playhead: live, or slowed down by STRETCH
            playhead = stretch ? playhead + speed : (double) w;
            const double maxLag = bufLen - sr * 2.5;
            if ((double) w - playhead > maxLag) playhead = (double) w;     // ran out of buffer: catch up
            if (playhead > (double) w) playhead = (double) w;

            // schedule grains
            timer += 1.0 / sr;
            while (pendingBurst > 0) { spawn (sizeSec, offSec, 0, v); --pendingBurst; }
            if (trigMode != 0)
            {
                if (pendingTrigger && i == 0) { pendingTrigger = false; for (int k = 0; k < count; ++k) spawn (sizeSec, offSec, k, v); }
            }
            else if (timer >= nextInterval)
            {
                timer = 0.0;
                const float rnd = v[iDensRnd];
                nextInterval = nominalInterval * std::max (0.05f, 1.0f + rnd * rng.bi() * 0.9f);
                for (int k = 0; k < count; ++k) spawn (sizeSec, offSec, k, v);
            }

            // render grains (compact active list, window from a lookup table, positions kept wrapped)
            float gl = 0, gr = 0;
            const double bl = (double) bufLen;
            for (int k = 0; k < nActive;)
            {
                Grain& g = grains[(size_t) active[(size_t) k]];
                const float wp = g.wpos;
                const int wi = (int) wp;
                const float e = (g.win[wi] + (g.win[wi + 1] - g.win[wi]) * (wp - (float) wi)) * g.gain;
                const int a = (int) g.pos;
                const float fr = (float) (g.pos - (double) a);
                const int b = a + 1 < bufLen ? a + 1 : 0;
                gl += (bufL[(size_t) a] + (bufL[(size_t) b] - bufL[(size_t) a]) * fr) * e * g.panL;
                gr += (bufR[(size_t) a] + (bufR[(size_t) b] - bufR[(size_t) a]) * fr) * e * g.panR;
                g.pos += g.inc;
                if (g.pos >= bl) g.pos -= bl; else if (g.pos < 0.0) g.pos += bl;
                g.wpos += g.winc;
                if (++g.i >= g.len) { g.active = false; active[(size_t) k] = active[(size_t) --nActive]; }
                else ++k;
            }
            gl *= norm; gr *= norm;
            gdl[0].push (gl); gdl[1].push (gr);

            // granulator dry/wet (the grain delay is heard on the dry side, so it shows up below 100% wet)
            const float gm = gmixS.next();
            const float dl = inL + dOutL, dr = inR + dOutR;
            L[i] = dl + (gl - dl) * gm;
            R[i] = dr + (gr - dr) * gm;
        }

        // ------------------------------------------------ FX 1 -> FX 2 (process the whole granulator output)
        for (auto& f : fx)
        {
            if (v[f.iOn] < 0.5f) continue;
            const int menu = (int) v[f.iType];
            const auto& list = sectionFxList (SecNebula);
            const int type = list[(size_t) std::clamp (menu, 0, (int) list.size() - 1)];
            float pn[6]; for (int k = 0; k < 6; ++k) pn[k] = v[f.iP[k]];
            f.unit.process (L, R, n, type, pn, v[f.iMix], v[f.iOut], t);
        }

        // ------------------------------------------------ master + section dry/wet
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

private:
    struct Grain
    {
        bool active = false;
        double pos = 0, inc = 1;
        int i = 0, len = 1;
        float panL = 1, panR = 1, gain = 1, shape = 0.5f;
        const float* win = nullptr;   // row of the window table
        float wpos = 0, winc = 0;     // position in that row
    };
    struct Slot { FxUnit unit; int iType = 0, iMix = 0, iOut = 0, iOn = 0; int iP[6] {}; };

    static float softLimit (float x) { return std::fabs (x) < 1.5f ? x : std::tanh (x / 1.5f) * 1.5f; }

    // Grain window. Shape 0 = almost square, 0.5 = Hann, 1 = narrow bell.
    static float window (float x, float s)
    {
        if (s <= 0.5f)
        {
            const float a = std::max (0.02f, s * 2.0f);
            if (x < a * 0.5f)        return 0.5f * (1.0f - std::cos (kTwoPi * x / a));
            if (x > 1.0f - a * 0.5f) return 0.5f * (1.0f - std::cos (kTwoPi * (1.0f - x) / a));
            return 1.0f;
        }
        const float h = 0.5f * (1.0f - std::cos (kTwoPi * x));
        return std::pow (h, 1.0f + (s - 0.5f) * 6.0f);
    }

    void spawn (float sizeSec, float offSec, int k, const float* v)
    {
        if (nActive >= kMaxGrains) return;
        int slot = -1;
        for (int c = 0; c < kMaxGrains; ++c) if (! grains[(size_t) c].active) { slot = c; break; }
        if (slot < 0) return;
        Grain* g = &grains[(size_t) slot];

        const float sizeRnd = v[iSizeRnd];
        const float len = std::max (0.0005f, sizeSec * (1.0f + sizeRnd * rng.bi() * 0.8f));
        const int steps = (int) v[iPitch] + (int) std::round (v[iPitchRnd] * 12.0f * rng.bi());
        const float semis = scaleStepsToSemitones (steps, (int) v[iScale]);
        const double rate = std::pow (2.0, semis / 12.0);
        const float pan = clampf (v[iPan] + v[iPanRnd] * rng.bi(), -1.0f, 1.0f);
        lastGrainPan = pan;

        g->active = true;
        g->len = std::max (16, (int) (len * sr));
        g->i = 0;
        g->gain = 1.0f;
        g->shape = v[iShape];
        g->panL = std::cos ((pan + 1.0f) * kPi * 0.25f) * 1.4142f;
        g->panR = std::sin ((pan + 1.0f) * kPi * 0.25f) * 1.4142f;
        const double offset = (double) k * offSec * sr;
        if (! reverse)
        {
            // start far enough back that a fast (pitched-up) grain never overtakes the write position
            const double lead = std::max (0.0, (rate - 1.0) * g->len);
            g->pos = playhead - 2.0 - lead - offset;
            g->inc = rate;
        }
        else
        {
            g->pos = playhead - 2.0 - offset;
            g->inc = -rate;
        }
        const double oldest = (double) w - bufLen + 8;
        const double span = std::fabs (g->inc) * g->len;
        if (g->pos - (reverse ? span : 0.0) < oldest) g->pos = oldest + (reverse ? span : 0.0);
        // store the read position wrapped into the ring so the render loop never needs a modulo
        g->pos = std::fmod (g->pos, (double) bufLen); if (g->pos < 0.0) g->pos += (double) bufLen;
        const int row = std::clamp ((int) std::lround (g->shape * (kWinShapes - 1)), 0, kWinShapes - 1);
        g->win = winTable.data() + (size_t) row * (kWinPts + 2);
        g->wpos = 0.0f; g->winc = (float) kWinPts / (float) g->len;
        active[(size_t) nActive++] = slot;
    }

    static constexpr int kWinShapes = 33, kWinPts = 512;
    std::vector<float> winTable;   // kWinShapes rows of kWinPts + 2 points (one guard point past the end)
    void buildWindowTable()
    {
        winTable.assign ((size_t) kWinShapes * (kWinPts + 2), 0.0f);
        for (int r = 0; r < kWinShapes; ++r)
            for (int k = 0; k <= kWinPts; ++k)
                winTable[(size_t) r * (kWinPts + 2) + (size_t) k] = window ((float) k / kWinPts, (float) r / (kWinShapes - 1));
    }
    std::array<int, kMaxGrains> active {};
    int nActive = 0, wi = 0;

    double sr = 48000;
    int bufLen = 1;
    std::vector<float> bufL, bufR, dryL, dryR;
    long long w = 0, lastRetrigSlot = -1;
    double playhead = 0, timer = 0, nextInterval = 0, freeBeats = 0;
    int pendingBurst = 0, trigMode = 0;
    bool pendingTrigger = false;
    bool reverse = false;
    std::array<Grain, kMaxGrains> grains {};
    DelayLine gdl[2];
    Biquad fbHp[2], fbLp[2], mHp[2], mLp[2];
    Compressor comp;
    Slot fx[2];
    Smooth gInS, gOutS, mixS, gmixS;
    Rng rng { 0xA11CE5u };

    int iIn, iOut, iMix, iRev, iStretch, iSpeed, iSpeedSync, iRetrig, iTime, iTimeSync, iTimeDiv, iFb, iFbHp, iFbLp,
        iDens, iDensSync, iDensDiv, iDensRnd, iOffset, iOffsetLock, iSize, iSizeLock, iSizeRnd, iCount, iPitch, iScale,
        iPitchRnd, iPan, iPanRnd, iShape, iGMix, iHp, iLp, iComp, iTrigMode, iDelayOn;
};
} // namespace sc
