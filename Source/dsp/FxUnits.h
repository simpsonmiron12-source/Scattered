#pragma once
// Scattered - the effect modules that go in the FX slots of all three sections.
// One FxUnit can become any module; each section only offers the modules listed in sectionFxList().

#include "Params.h"

namespace sc
{
// ------------------------------------------------------------------ reverb (Schroeder/Moorer comb + allpass network)
struct Comb
{
    std::vector<float> b; int i = 0; float store = 0;
    void prepare (int n) { b.assign ((size_t) std::max (1, n), 0.0f); i = 0; store = 0; }
    float process (float x, float fb, float damp)
    {
        const float out = b[(size_t) i];
        store = out * (1.0f - damp) + store * damp;
        b[(size_t) i] = x + store * fb;
        if (++i >= (int) b.size()) i = 0;
        return out;
    }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); store = 0; }
};
struct Allpass
{
    std::vector<float> b; int i = 0;
    void prepare (int n) { b.assign ((size_t) std::max (1, n), 0.0f); i = 0; }
    float process (float x)
    {
        const float bo = b[(size_t) i];
        b[(size_t) i] = x + bo * 0.5f;
        if (++i >= (int) b.size()) i = 0;
        return bo - x;
    }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
};

struct Reverb
{
    std::array<Comb, 8> cl, cr;
    std::array<Allpass, 4> al, ar;
    DelayLine pre[2];
    Biquad hp[2];
    void prepare (double sr)
    {
        static const int ct[] { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        static const int at[] { 556, 441, 341, 225 };
        const double k = sr / 44100.0;
        for (int i = 0; i < 8; ++i) { cl[(size_t) i].prepare ((int) (ct[i] * k)); cr[(size_t) i].prepare ((int) ((ct[i] + 23) * k)); }
        for (int i = 0; i < 4; ++i) { al[(size_t) i].prepare ((int) (at[i] * k)); ar[(size_t) i].prepare ((int) ((at[i] + 23) * k)); }
        for (auto& d : pre) d.prepare ((int) (sr * 0.3));
    }
    void clear()
    {
        for (auto& c : cl) c.clear();
        for (auto& c : cr) c.clear();
        for (auto& a : al) a.clear();
        for (auto& a : ar) a.clear();
        for (auto& d : pre) d.clear();
        hp[0].reset(); hp[1].reset();
    }
};

// ------------------------------------------------------------------ the module
struct FxUnit
{
    double sr = 48000;
    int lastType = -1;
    Rng rng { 0x51A7u };

    // shared state
    DelayLine dl[2];                 // chorus / flanger / delay
    float lfoPhase = 0, fbState[2] {};
    // phaser: [chain][channel][stage]
    float ap[2][2][32] {};
    float phPhase = 0, phFb[2] {}, phA[2][2] {};
    unsigned phTick = 0, fTick = 0;
    // frequency shifter
    float hzX[2][2][4][2] {}, hzY[2][2][4][2] {};
    float hzDelay[2] {}, shPhase = 0, shFb[2] {};
    // filter
    Svf svf[2][2];
    EnvFollower env;
    // eq
    Biquad eq[2][2];
    // compressor
    Compressor comp;
    // distortion
    Biquad dPre[2], dHp[2], dLp[2];
    // bit reducer
    float holdL = 0, holdR = 0; int holdCount = 0;
    // reverb
    Reverb rv;
    // delay filters
    Biquad delHp[2], delLp[2];

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : dl) d.prepare ((int) (sr * 4.1));
        rv.prepare (sr);
        comp.prepare (sr);
        reset();
    }

    void reset()
    {
        for (auto& d : dl) d.clear();
        std::memset (ap, 0, sizeof (ap)); std::memset (hzX, 0, sizeof (hzX)); std::memset (hzY, 0, sizeof (hzY));
        fbState[0] = fbState[1] = phFb[0] = phFb[1] = shFb[0] = shFb[1] = hzDelay[0] = hzDelay[1] = 0;
        for (auto& c : svf) for (auto& s : c) s.reset();
        for (auto& c : eq) for (auto& b : c) b.reset();
        for (int c = 0; c < 2; ++c) { dPre[c].reset(); dHp[c].reset(); dLp[c].reset(); delHp[c].reset(); delLp[c].reset(); }
        env.reset(); rv.clear(); holdCount = 0; holdL = holdR = 0;
    }

    // pn = the six generic 0..1 slot parameters. mix 0..1, outDb output trim.
    void process (float* L, float* R, int n, int type, const float* pn, float mix, float outDb, const Transport& t)
    {
        if (type != lastType) { reset(); lastType = type; }
        if (type == FxNone || n <= 0) return;

        const auto& spec = fxSpecs (type);
        float p[6];
        for (int i = 0; i < 6; ++i) p[i] = spec[(size_t) i].used ? spec[(size_t) i].fromNorm (pn[i]) : 0.0f;
        const float outG = dbToGain (outDb);
        mix = clampf (mix, 0, 1);

        for (int i = 0; i < n; ++i)
        {
            const float dryL = L[i], dryR = R[i];
            float wl = dryL, wr = dryR;
            switch (type)
            {
                case FxBitReducer: bitReduce (wl, wr, p); break;
                case FxChorus:     chorus (wl, wr, p, false); break;
                case FxFlanger:    chorus (wl, wr, p, true); break;
                case FxPhaser:     phaser (wl, wr, p); break;
                case FxFreqShift:  freqShift (wl, wr, p); break;
                case FxFilter:     filter (wl, wr, p); break;
                case FxEq:         wl = eq[0][1].process (eq[0][0].process (wl)); wr = eq[1][1].process (eq[1][0].process (wr)); break;
                case FxComp:       compress (wl, wr, p); break;
                case FxDistortion: distort (wl, wr, p); break;
                case FxDelay:      delay (wl, wr, p, t); break;
                case FxReverb:     reverb (wl, wr, p); break;
                default: break;
            }
            L[i] = (dryL + (wl - dryL) * mix) * outG;
            R[i] = (dryR + (wr - dryR) * mix) * outG;
        }
        prepareNext (type, p);
    }

    // Coefficients for the next call (called once per sub-block, so modulation is smooth enough and cheap).
    void prepareNext (int type, const float* p)
    {
        if (type == FxEq)
        {
            const bool shelf = p[0] >= 0.5f;
            for (int c = 0; c < 2; ++c)
            {
                eq[c][0].set (shelf ? Biquad::LowShelf : Biquad::Peak, sr, p[1], shelf ? 0.7071f : p[5], p[2]);
                eq[c][1].set (shelf ? Biquad::HighShelf : Biquad::Peak, sr, p[3], shelf ? 0.7071f : p[5], p[4]);
            }
        }
        else if (type == FxDistortion)
        {
            for (int c = 0; c < 2; ++c)
            {
                dPre[c].set (Biquad::HighShelf, sr, 2500.0f, 0.7071f, p[2] * 12.0f);
                dHp[c].set (Biquad::HP, sr, p[3], 0.7071f);
                dLp[c].set (Biquad::LP, sr, std::min (p[4], (float) sr * 0.45f), 0.7071f);
            }
        }
        else if (type == FxDelay)
        {
            for (int c = 0; c < 2; ++c) { delHp[c].set (Biquad::HP, sr, p[3], 0.7071f); delLp[c].set (Biquad::LP, sr, std::min (p[4], (float) sr * 0.45f), 0.7071f); }
        }
        else if (type == FxReverb)
        {
            for (int c = 0; c < 2; ++c) rv.hp[c].set (Biquad::HP, sr, p[3], 0.7071f);
        }
        else if (type == FxComp)
        {
            comp.set (p[0], p[1], p[2], p[3], p[4]);
        }
    }

    // ---------------------------------------------------------------- modules
    void bitReduce (float& l, float& r, const float* p)
    {
        if (--holdCount <= 0)
        {
            holdL = l; holdR = r;
            const float ds = std::max (1.0f, p[1] * (1.0f + p[2] * rng.bi() * 0.5f));
            holdCount = (int) ds;
        }
        const float q = std::pow (2.0f, std::max (1.0f, p[0]) - 1.0f);
        l = std::round (holdL * q) / q; r = std::round (holdR * q) / q;
    }

    void chorus (float& l, float& r, const float* p, bool flanger)
    {
        const float rate = p[0], depthMs = p[1], baseMs = p[2], fb = p[3], stereo = p[4] / 360.0f;
        const int voices = flanger ? 1 : std::clamp ((int) std::round (p[5]), 1, 4);
        lfoPhase = fracf (lfoPhase + rate / (float) sr);
        float in[2] { l, r }, out[2] { 0, 0 };
        for (int c = 0; c < 2; ++c)
        {
            float acc = 0;
            for (int v = 0; v < voices; ++v)
            {
                const float ph = lfoPhase + (c == 1 ? stereo : 0.0f) + (float) v / (float) voices;
                const float ms = baseMs + depthMs * 0.5f * (1.0f + std::sin (kTwoPi * ph));
                acc += dl[c].read (ms * 0.001f * (float) sr);
            }
            out[c] = acc / (float) voices;
            dl[c].push (in[c] + clampf (fb, -0.95f, 0.95f) * out[c]);
        }
        l = out[0]; r = out[1];
    }

    void phaser (float& l, float& r, const float* p)
    {
        const float rate = p[0], depth = p[1], centre = p[2], fb = p[3];
        const int stages = std::clamp (((int) std::round (p[4]) / 2) * 2, 2, 32);
        const bool barber = p[5] >= 0.5f;
        phPhase = fracf (phPhase + rate / (float) sr);
        const bool upd = (phTick++ & 7) == 0;   // allpass coefficients move slowly: refresh every 8 samples
        float in[2] { l, r };
        for (int c = 0; c < 2; ++c)
        {
            if (! barber)
            {
                if (upd)
                {
                    const float lfo = std::sin (kTwoPi * (phPhase + c * 0.25f));
                    const float f = clampf (centre * std::pow (2.0f, depth * 3.0f * lfo), 20.0f, (float) sr * 0.45f);
                    const float tn = std::tan (kPi * f / (float) sr); phA[0][c] = (tn - 1.0f) / (tn + 1.0f);
                }
                const float a = phA[0][c];
                float x = in[c] + phFb[c] * fb;
                for (int s = 0; s < stages; ++s) { float& z = ap[0][c][s]; const float y = a * x + z; z = x - a * y; x = y; }
                phFb[c] = x;
                (c == 0 ? l : r) = 0.5f * (in[c] + x);
            }
            else
            {
                // Barberpole: two sweeps that always rise, half a cycle apart, cross-faded so the motion never resets.
                float sum = 0;
                for (int k = 0; k < 2; ++k)
                {
                    const float ph = fracf (phPhase + k * 0.5f + c * 0.13f);
                    if (upd)
                    {
                        const float f = clampf (centre / 8.0f * std::pow (2.0f, 6.0f * ph), 20.0f, (float) sr * 0.45f);
                        const float tn = std::tan (kPi * f / (float) sr); phA[k][c] = (tn - 1.0f) / (tn + 1.0f);
                    }
                    const float a = phA[k][c];
                    float x = in[c] + phFb[c] * fb * 0.5f;
                    for (int s = 0; s < stages; ++s) { float& z = ap[k][c][s]; const float y = a * x + z; z = x - a * y; x = y; }
                    const float w = std::sin (kPi * ph);
                    sum += x * w * w;
                }
                phFb[c] = sum;
                (c == 0 ? l : r) = 0.5f * (in[c] + sum);
            }
        }
    }

    // Hilbert transformer: two chains of four 2nd-order allpasses (90 degrees apart over most of the audio band).
    float hilbertStage (float x, float coef, float* xs, float* ys)
    {
        const float a2 = coef * coef;
        const float y = a2 * (x + ys[1]) - xs[1];
        xs[1] = xs[0]; xs[0] = x; ys[1] = ys[0]; ys[0] = y;
        return y;
    }
    void freqShift (float& l, float& r, const float* p)
    {
        static const float ca[] { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static const float cb[] { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        const float shift = p[0] + p[1], fb = p[2];
        const bool flip = p[3] >= 0.5f;
        shPhase = fracf (shPhase + shift / (float) sr);
        const float cs = std::cos (kTwoPi * shPhase), sn = std::sin (kTwoPi * shPhase);
        float in[2] { l, r };
        for (int c = 0; c < 2; ++c)
        {
            float x = in[c] + shFb[c] * fb;
            float i1 = x, q1 = x;
            for (int s = 0; s < 4; ++s) { i1 = hilbertStage (i1, ca[s], hzX[c][0][s], hzY[c][0][s]); q1 = hilbertStage (q1, cb[s], hzX[c][1][s], hzY[c][1][s]); }
            const float re = hzDelay[c]; hzDelay[c] = i1;           // one-sample delay on the first path
            const float sign = (flip && c == 1) ? -1.0f : 1.0f;
            const float y = re * cs - sign * q1 * sn;
            shFb[c] = y;
            (c == 0 ? l : r) = y;
        }
    }

    void filter (float& l, float& r, const float* p)
    {
        const int mode = (int) p[0];
        const float cutoff = p[1], res = p[2], drive = p[3], envAmt = p[4];
        env.set (sr, 3.0f, p[5]);
        const float e = env.process (std::max (std::fabs (l), std::fabs (r)));
        const bool fourPole = mode % 2 == 1;
        const bool upd = (fTick++ & 7) == 0;   // refresh the filter coefficients every 8 samples
        const float f = upd ? clampf (cutoff * std::pow (2.0f, envAmt * clampf (e * 2.0f, 0.0f, 1.0f) * 5.0f), 20.0f, (float) sr * 0.45f) : 0.0f;
        float* ch[2] { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            float x = *ch[c];
            if (drive > 0.0f) { const float g = 1.0f + drive * 9.0f; x = std::tanh (x * g) / std::tanh (g) ; }
            for (int st = 0; st < (fourPole ? 2 : 1); ++st)
            {
                if (upd) svf[c][st].set (sr, f, fourPole ? res * 0.8f : res);
                float bp, hp; const float lp = svf[c][st].process (x, bp, hp);
                x = mode <= 1 ? lp : mode <= 3 ? hp : bp;
            }
            *ch[c] = x;
        }
    }

    void compress (float& l, float& r, const float* p)
    {
        const float warmth = p[5];
        if (warmth > 0.0f)
        {
            const float g = 1.0f + warmth * 3.0f;
            l = lerp (l, std::tanh (l * g) / g * 1.2f, warmth);
            r = lerp (r, std::tanh (r * g) / g * 1.2f, warmth);
        }
        comp.process (l, r);
    }

    static float shapeDist (float x, int mode)
    {
        switch (mode)
        {
            case 0:  return std::tanh (x);
            case 1:  return clampf (x, -1.0f, 1.0f);
            case 2:  { float y = x; for (int k = 0; k < 4 && std::fabs (y) > 1.0f; ++k) y = y > 1.0f ? 2.0f - y : -2.0f - y; return clampf (y, -1, 1); }
            default: return x >= 0 ? std::tanh (x * 1.2f) : std::tanh (x * 0.7f) * 0.9f;    // crunch: asymmetric, tube-like
        }
    }
    void distort (float& l, float& r, const float* p)
    {
        const int mode = (int) p[0];
        const float g = 1.0f + p[1] * p[1] * 59.0f;
        const float comp = 1.0f / (1.0f + p[1] * 1.5f);
        float* ch[2] { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            float x = dHp[c].process (*ch[c]);
            x = dPre[c].process (x);
            x = shapeDist (x * g, mode);
            *ch[c] = dLp[c].process (x) * comp * 1.4f;
        }
    }

    void delay (float& l, float& r, const float* p, const Transport& t)
    {
        const float secs = (float) std::min (4.0, divisionSeconds ((int) p[0], t.bpm));
        const float fb = p[1];
        const bool ping = p[2] >= 0.5f;
        const float spread = p[5];
        const float dL = secs * (float) sr, dR = secs * (float) sr * (1.0f + spread * 0.12f);
        const float yl = dl[0].read (dL), yr = dl[1].read (ping ? dL : dR);
        const float fl = delLp[0].process (delHp[0].process (yl)), fr = delLp[1].process (delHp[1].process (yr));
        if (ping) { dl[0].push (0.5f * (l + r) + fr * fb); dl[1].push (fl * fb); }
        else      { dl[0].push (l + fl * fb);              dl[1].push (r + fr * fb); }
        l = fl; r = fr;
    }

    void reverb (float& l, float& r, const float* p)
    {
        const bool freeze = p[5] >= 0.5f;
        const float room = freeze ? 1.0f : 0.70f + p[0] * 0.28f;
        const float damp = freeze ? 0.0f : p[2] * 0.4f;
        const float input = freeze ? 0.0f : 0.015f;
        const float pre = p[1] * 0.001f * (float) sr;
        rv.pre[0].push (l); rv.pre[1].push (r);
        const float x = (rv.pre[0].read (pre) + rv.pre[1].read (pre)) * input;
        float ol = 0, orr = 0;
        for (int i = 0; i < 8; ++i) { ol += rv.cl[(size_t) i].process (x, room, damp); orr += rv.cr[(size_t) i].process (x, room, damp); }
        for (int i = 0; i < 4; ++i) { ol = rv.al[(size_t) i].process (ol); orr = rv.ar[(size_t) i].process (orr); }
        ol = rv.hp[0].process (ol) * 3.0f; orr = rv.hp[1].process (orr) * 3.0f;
        const float w = p[4];
        const float w1 = 0.5f * (1.0f + w), w2 = 0.5f * (1.0f - w);
        l = ol * w1 + orr * w2;
        r = orr * w1 + ol * w2;
    }
};
} // namespace sc
