#pragma once
// Scattered - modulation sources:
//   LoopEnvelope : drawable looping envelope (Nebula and Corona have two each)
//   Rhythm       : LFO / step sequencer / sidechain follower with Flux (Pulsar has four)
//   ModMatrix    : source -> parameter assignments with depth, applied in normalised space

#include "Params.h"

namespace sc
{
// ======================================================================== looping envelopes
struct EnvPoint { float x = 0, y = 0, curve = 0; };     // curve bends the segment that starts at this point

struct EnvShape
{
    static constexpr int kMax = 64;
    int n = 0;
    std::array<EnvPoint, kMax> p {};

    void clear()                              { n = 0; }
    void add (float x, float y, float c = 0)  { if (n < kMax) p[(size_t) n++] = { clampf (x, 0, 1), clampf (y, 0, 1), clampf (c, -1, 1) }; }
    void sort()                               { std::sort (p.begin(), p.begin() + n, [] (const EnvPoint& a, const EnvPoint& b) { return a.x < b.x; }); }

    static float bend (float t, float c)
    {
        if (std::fabs (c) < 1.0e-3f) return t;
        const float k = c * 8.0f;
        return (std::exp (k * t) - 1.0f) / (std::exp (k) - 1.0f);
    }

    float eval (float phase) const
    {
        if (n == 0) return 0.0f;
        if (n == 1) return p[0].y;
        phase = fracf (phase);
        for (int i = 0; i < n - 1; ++i)
        {
            const auto& a = p[(size_t) i]; const auto& b = p[(size_t) i + 1];
            if (phase >= a.x && phase <= b.x)
            {
                const float w = b.x - a.x;
                const float t = w > 1.0e-6f ? (phase - a.x) / w : 0.0f;
                return lerp (a.y, b.y, bend (t, a.curve));
            }
        }
        // wrap segment: last point -> first point (through x = 1)
        const auto& a = p[(size_t) n - 1]; const auto& b = p[0];
        const float w = (1.0f - a.x) + b.x;
        const float d = phase >= a.x ? phase - a.x : (1.0f - a.x) + phase;
        const float t = w > 1.0e-6f ? d / w : 0.0f;
        return lerp (a.y, b.y, bend (t, a.curve));
    }

    // Built-in shapes for the envelope preset menu.
    static const std::vector<std::string>& presetNames()
    {
        static const std::vector<std::string> v { "Sine", "Triangle", "Ramp Up", "Ramp Down", "Square", "Pulse", "Steps 4", "Steps 8",
                                                  "Bounce", "Gate 3", "Swell", "Pluck" };
        return v;
    }
    static EnvShape preset (int i)
    {
        EnvShape s;
        switch (i)
        {
            case 0:  for (int k = 0; k <= 16; ++k) s.add (k / 16.0f, 0.5f + 0.5f * std::sin (kTwoPi * k / 16.0f)); break;
            case 1:  s.add (0, 0); s.add (0.5f, 1); s.add (1, 0); break;
            case 2:  s.add (0, 0); s.add (1, 1); break;
            case 3:  s.add (0, 1); s.add (1, 0); break;
            case 4:  s.add (0, 1); s.add (0.499f, 1); s.add (0.5f, 0); s.add (1, 0); break;
            case 5:  s.add (0, 1); s.add (0.15f, 1); s.add (0.151f, 0); s.add (1, 0); break;
            case 6:  for (int k = 0; k < 4; ++k) { s.add (k / 4.0f, k / 3.0f); s.add (k / 4.0f + 0.249f, k / 3.0f); } break;
            case 7:  for (int k = 0; k < 8; ++k) { s.add (k / 8.0f, k / 7.0f); s.add (k / 8.0f + 0.124f, k / 7.0f); } break;
            case 8:  s.add (0, 1, 0.6f); s.add (0.5f, 0, -0.6f); s.add (0.75f, 0.5f, 0.6f); s.add (1, 0); break;
            case 9:  for (int k = 0; k < 3; ++k) { const float x = k / 3.0f; s.add (x, 1); s.add (x + 0.2f, 1); s.add (x + 0.201f, 0); s.add (x + 0.33f, 0); } break;
            case 10: s.add (0, 0, 0.7f); s.add (0.8f, 1, -0.5f); s.add (1, 0); break;
            default: s.add (0, 1, -0.8f); s.add (0.4f, 0); s.add (1, 0); break;
        }
        s.sort();
        return s;
    }
    static EnvShape random (Rng& rng, int points = 8)
    {
        EnvShape s;
        for (int k = 0; k < points; ++k) s.add (k / (float) points, rng.uni(), rng.bi() * 0.6f);
        s.add (1.0f, s.p[0].y);
        return s;
    }
};

struct LoopEnvelope
{
    EnvShape shape = EnvShape::preset (0);
    double phase = 0.0;
    float humRate = 1.0f, humOffset = 0.0f, value = 0.0f;
    Rng rng { 0xBEEF1234u };

    // Advances by n samples and returns the value at the new position (0..1).
    float advance (int n, const Transport& t, float rateHz, bool sync, int div, float humanize)
    {
        const double prev = phase;
        if (sync)
        {
            const double cycleBeats = divisionBeats (div);
            if (t.playing) phase = fracd (t.ppq / cycleBeats);
            else           phase = fracd (phase + n / (divisionSeconds (div, t.bpm) * t.sampleRate) * humRate);
        }
        else
        {
            phase = fracd (phase + (double) rateHz * humRate * n / t.sampleRate);
        }
        if (phase < prev)       // a new cycle started: draw new humanize offsets
        {
            humRate   = 1.0f + humanize * 0.25f * rng.bi();
            humOffset = humanize * 0.15f * rng.bi();
        }
        value = clampf (shape.eval ((float) phase) + humOffset, 0.0f, 1.0f);
        return value;
    }
    void reset() { phase = 0; humRate = 1; humOffset = 0; }
};

// ======================================================================== Pulsar rhythms
struct StepPattern
{
    std::array<float, 32> v {};
    StepPattern() { for (int i = 0; i < 32; ++i) v[(size_t) i] = (i % 4 == 0) ? 1.0f : (i % 2 == 0 ? 0.5f : 0.15f); }
};

struct Rhythm
{
    enum Type { LFO = 0, Step = 1, Sidechain = 2 };

    // settings, refreshed once per sub-block by the Pulsar engine
    int type = Step, lfoShape = 0, rateDiv = 6, steps = 16, stepShape = 1, scMode = 1;
    float phaseOffset = 0, chaos = 0, swing = 0, atkMs = 5, relMs = 150, gainDb = 0, offsetMs = 0, flux = 0;
    bool fullRange = false;
    StepPattern pattern;

    // state
    double pos = 0.0;            // LFO: cycles, Step: steps
    float value = 0.0f;          // native output (LFO -1..1, Step 0..1, Sidechain see below)
    float held = 0, prevHeld = 0, chaosGain = 1;
    int lastCycle = -1, lastStep = -1;
    bool stepTrigger = false;    // true for the sub-block in which a strong step started (drives Shatter)
    float stepTriggerValue = 0;
    Rng rng;
    EnvFollower follower;
    DelayLine scDelay;
    double sr = 48000;

    explicit Rhythm (uint32_t seed = 7) : rng (seed) {}
    void prepare (double sampleRate) { sr = sampleRate; scDelay.prepare ((int) (sampleRate * 0.11) + 8); follower.reset(); }

    // process n samples. otherValue is the other rhythm on the same engine (for Flux). sc may be null.
    float process (int n, const Transport& t, float otherValue, const float* scL, const float* scR)
    {
        stepTrigger = false;
        if (type == Sidechain)
        {
            follower.set (sr, atkMs, relMs);
            const float g = dbToGain (gainDb);
            const float off = offsetMs * 0.001f * (float) sr;
            for (int i = 0; i < n; ++i)
            {
                const float x = scL ? std::max (std::fabs (scL[i]), std::fabs (scR ? scR[i] : scL[i])) : 0.0f;
                scDelay.push (x);
                follower.process (scDelay.read (off));
            }
            const float e = clampf (follower.env * g, 0.0f, 1.0f);
            if (fullRange) value = scMode == 0 ? e * 2.0f - 1.0f : 1.0f - e * 2.0f;
            else           value = scMode == 0 ? e : -e;
            return value;
        }

        const double unitBeats = divisionBeats (rateDiv);                     // one LFO cycle or one step
        const double fluxMult  = std::pow (2.0, (double) flux * otherValue * 3.0);
        const bool locked = t.playing && std::fabs (flux) < 1.0e-4f;
        if (locked) pos = t.ppq / unitBeats;
        else        pos += (double) n / (unitBeats * 60.0 / std::max (20.0, t.bpm) * sr) * fluxMult;

        if (type == LFO)
        {
            const double cyc = pos + phaseOffset;
            const int cycle = (int) std::floor (cyc);
            if (cycle != lastCycle)
            {
                lastCycle = cycle;
                prevHeld = held; held = rng.bi();
                chaosGain = 1.0f - chaos * rng.uni();
            }
            value = lfoValue ((float) fracd (cyc)) * chaosGain;
            return value;
        }

        // Step sequencer with swing (every second step is pushed late)
        const int count = std::clamp (steps, 1, 32);
        const double total = fracd (pos / count) * count;                  // 0..count steps
        const int pair = (int) std::floor (total / 2.0);
        const double inPair = total - pair * 2.0;
        const double boundary = 1.0 + std::clamp ((double) swing, 0.0, 1.0) * 0.66;
        int idx; double u;
        if (inPair < boundary) { idx = pair * 2;     u = inPair / boundary; }
        else                   { idx = pair * 2 + 1; u = (inPair - boundary) / (2.0 - boundary); }
        idx %= count;
        const float v = pattern.v[(size_t) idx];
        if (idx != lastStep)
        {
            lastStep = idx;
            if (v >= 0.5f) { stepTrigger = true; stepTriggerValue = v; }
        }
        const float uf = (float) clampd (u);
        switch (stepShape)
        {
            case 0:  value = v * std::exp (-uf * 8.0f); break;   // pluck
            case 1:  value = v * (1.0f - uf); break;               // decay back to zero
            case 2:  value = v * std::sin (kPi * uf); break;       // swell
            default: value = v; break;                             // square: jumps between values
        }
        return value;
    }

    float lfoValue (float p) const
    {
        switch (lfoShape)
        {
            case 0:  return std::sin (kTwoPi * p);
            case 1:  return 1.0f - 4.0f * std::fabs (p - 0.5f);
            case 2:  return 2.0f * p - 1.0f;
            case 3:  return 1.0f - 2.0f * p;
            case 4:  return p < 0.5f ? 1.0f : -1.0f;
            case 5:  return p < 0.15f ? 1.0f : -1.0f;
            case 6:  return p < 0.75f ? 1.0f : -1.0f;
            case 7:  return held;
            case 8:  { const float s = p * p * (3.0f - 2.0f * p); return lerp (prevHeld, held, s); }
            case 9:  return 2.0f * std::exp (-p * 5.0f) - 1.0f;
            case 10: return 2.0f * (1.0f - std::exp (-p * 5.0f)) / (1.0f - std::exp (-5.0f)) - 1.0f;
            default: return std::floor (p * 4.0f) / 3.0f * 2.0f - 1.0f;
        }
    }
    static double clampd (double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
    void reset() { pos = 0; lastCycle = lastStep = -1; follower.reset(); scDelay.clear(); value = 0; }
};

// ======================================================================== modulation matrix
// Sources per section:
//   Nebula / Corona : 0 Env 1, 1 Env 2, 2 Macro 1, 3 Macro 2
//   Pulsar          : 0..3 Rhythm 1..4, 4 XY X (engine B), 5 XY Y (engine A)
struct ModEntry
{
    int section = SecNebula;
    int source = 0;
    int target = -1;          // index into ParamTable
    float depth = 0.5f;       // -1..1, in normalised parameter units
    bool bipolar = false;     // unipolar sources only: centre the modulation on the knob
    float offset = 0.0f;      // moves the modulation's zero point away from the knob position (-1..1, normalised)
};

struct ModMatrix
{
    static constexpr int kMax = 96;
    int n = 0;
    std::array<ModEntry, kMax> e {};
    bool add (const ModEntry& m) { if (n >= kMax) return false; e[(size_t) n++] = m; return true; }
    void remove (int i)          { if (i < 0 || i >= n) return; for (int k = i; k < n - 1; ++k) e[(size_t) k] = e[(size_t) k + 1]; --n; }
    int find (int section, int source, int target) const
    {
        for (int i = 0; i < n; ++i) if (e[(size_t) i].section == section && e[(size_t) i].source == source && e[(size_t) i].target == target) return i;
        return -1;
    }
};

// Global sources (Phase 2) reach every section: 0 Input follower, 1 Transient, 2 Scatter knob, 3 Grain activity
inline const char* modSourceName (int section, int source)
{
    static const char* gp[] { "Follower", "Transient", "Scatter", "Grains" };
    static const char* np[] { "Env 1", "Env 2", "Macro 1", "Macro 2" };
    static const char* pp[] { "Rhythm 1", "Rhythm 2", "Rhythm 3", "Rhythm 4", "XY X", "XY Y" };
    if (section == SecGlobal) return gp[std::clamp (source, 0, 3)];
    if (section == SecPulsar) return pp[std::clamp (source, 0, 5)];
    return np[std::clamp (source, 0, 3)];
}
inline int modSourceCount (int section) { return section == SecPulsar ? 6 : 4; }

// Pulsar rhythms only reach their own engine (rhythms 1-2 -> engine A, 3-4 -> engine B), as in the original design.
inline bool pulsarSourceCanReach (int source, const std::string& targetId)
{
    const bool engineA = targetId.rfind ("p.A.", 0) == 0, engineB = targetId.rfind ("p.B.", 0) == 0;
    if (source <= 1 || source == 5) return engineA;
    return engineB;
}
} // namespace sc
