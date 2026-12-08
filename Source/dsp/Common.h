#pragma once
// Scattered - shared DSP building blocks (plain C++17, no JUCE, so the engine tests build anywhere).

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace sc
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
inline float dbToGain (float db)                  { return db <= -95.0f ? 0.0f : std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)                   { return g <= 1.0e-6f ? -120.0f : 20.0f * std::log10 (g); }
inline float lerp (float a, float b, float t)     { return a + (b - a) * t; }
inline float fracf (float x)                      { return x - std::floor (x); }
inline double fracd (double x)                    { return x - std::floor (x); }

// Fast, allocation-free random numbers for the audio thread.
struct Rng
{
    uint32_t s;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    uint32_t next()   { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni()       { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // 0..1
    float bi()        { return uni() * 2.0f - 1.0f; }                              // -1..1
};

// One-pole parameter smoother.
struct Smooth
{
    float v = 0.0f, target = 0.0f, coeff = 0.0f;
    bool started = false;              // the first set() jumps straight to the value (no fade-in from zero)
    void prepare (double sr, float ms) { coeff = std::exp (-1.0f / std::max (1.0f, (float) sr * ms * 0.001f)); started = false; }
    void reset (float x)               { v = target = x; started = true; }
    void set (float x)                 { if (! started) reset (x); else target = x; }
    float next()                       { v = target + (v - target) * coeff; return v; }
};

// Host transport, passed to everything that syncs to tempo.
struct Transport
{
    double sampleRate = 48000.0;
    double bpm        = 120.0;
    double ppq        = 0.0;     // quarter notes at the start of the block
    bool   playing    = false;
};

// Musical divisions shared by every tempo-synced control. Lengths are in quarter notes.
struct Division { const char* name; double beats; };
inline const std::vector<Division>& divisions()
{
    static const std::vector<Division> d {
        { "1/64T", 1.0 / 24 }, { "1/64", 1.0 / 16 }, { "1/32T", 1.0 / 12 }, { "1/32", 1.0 / 8 }, { "1/32D", 3.0 / 16 },
        { "1/16T", 1.0 / 6 },  { "1/16", 0.25 },     { "1/16D", 0.375 },    { "1/8T", 1.0 / 3 }, { "1/8", 0.5 },
        { "1/8D", 0.75 },      { "1/4T", 2.0 / 3 },  { "1/4", 1.0 },        { "1/4D", 1.5 },     { "1/2T", 4.0 / 3 },
        { "1/2", 2.0 },        { "1/2D", 3.0 },      { "1 bar", 4.0 },      { "2 bars", 8.0 },   { "4 bars", 16.0 },
        { "8 bars", 32.0 } };
    return d;
}
inline double divisionBeats (int i)  { const auto& d = divisions(); return d[(size_t) std::clamp (i, 0, (int) d.size() - 1)].beats; }
inline double divisionSeconds (int i, double bpm) { return divisionBeats (i) * 60.0 / std::max (20.0, bpm); }

// RBJ biquad, transposed direct form II.
struct Biquad
{
    enum Type { LP, HP, BP, Notch, LowShelf, HighShelf, Peak };
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void set (Type t, double sr, float freq, float q, float gainDb = 0.0f)
    {
        freq = clampf (freq, 10.0f, (float) sr * 0.49f);
        q    = std::max (0.05f, q);
        const double w = 2.0 * 3.14159265358979323846 * freq / sr, cw = std::cos (w), sw = std::sin (w);
        const double A = std::pow (10.0, gainDb / 40.0), alpha = sw / (2.0 * q);
        double B0 = 1, B1 = 0, B2 = 0, A0 = 1, A1 = 0, A2 = 0;
        switch (t)
        {
            case LP:    B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case HP:    B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case BP:    B0 = alpha; B1 = 0; B2 = -alpha; A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Notch: B0 = 1; B1 = -2 * cw; B2 = 1; A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Peak:  B0 = 1 + alpha * A; B1 = -2 * cw; B2 = 1 - alpha * A; A0 = 1 + alpha / A; A1 = -2 * cw; A2 = 1 - alpha / A; break;
            case LowShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) - (A - 1) * cw + s); B1 = 2 * A * ((A - 1) - (A + 1) * cw); B2 = A * ((A + 1) - (A - 1) * cw - s);
                A0 = (A + 1) + (A - 1) * cw + s;       A1 = -2 * ((A - 1) + (A + 1) * cw);    A2 = (A + 1) + (A - 1) * cw - s;
                break;
            }
            case HighShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) + (A - 1) * cw + s); B1 = -2 * A * ((A - 1) + (A + 1) * cw); B2 = A * ((A + 1) + (A - 1) * cw - s);
                A0 = (A + 1) - (A - 1) * cw + s;       A1 = 2 * ((A - 1) - (A + 1) * cw);      A2 = (A + 1) - (A - 1) * cw - s;
                break;
            }
        }
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0); a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
    float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset()            { z1 = z2 = 0.0f; }
};

// 24 dB/oct Linkwitz-Riley style high/low pass: two cascaded Butterworth biquads.
struct Filter24
{
    Biquad a, b;
    void set (bool highpass, double sr, float f)
    {
        a.set (highpass ? Biquad::HP : Biquad::LP, sr, f, 0.7071f);
        b = Biquad { a.b0, a.b1, a.b2, a.a1, a.a2, b.z1, b.z2 };
    }
    float process (float x) { return b.process (a.process (x)); }
    void reset()            { a.reset(); b.reset(); }
};

// Topology-preserving state variable filter (Zavalishin). Stable under fast modulation.
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (double sr, float freq, float res01)
    {
        freq = clampf (freq, 15.0f, (float) sr * 0.45f);
        g  = std::tan (kPi * freq / (float) sr);
        k  = 2.0f - 1.96f * clampf (res01, 0.0f, 1.0f);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    // returns lp, writes bp and hp
    float process (float x, float& bp, float& hp)
    {
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        bp = v1; hp = x - k * v1 - v2;
        return v2;
    }
    void reset() { ic1 = ic2 = 0; }
};

// Power-of-two circular delay line with fractional (linear) reads.
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    void prepare (int maxSamples) { int n = 1; while (n < maxSamples + 4) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear()                  { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x)           { buf[(size_t) w] = x; w = (w + 1) & mask; }
    float read (float delay) const  // delay in samples behind the newest sample
    {
        const float rp = (float) (w - 1) - std::max (0.0f, delay);
        const float fl = std::floor (rp);
        const int i = (int) fl;
        const float f = rp - fl;
        const float a = buf[(size_t) (i & mask)], b = buf[(size_t) ((i + 1) & mask)];
        return a + (b - a) * f;
    }
    int size() const { return mask + 1; }
};

// Peak envelope follower (attack / release in ms).
struct EnvFollower
{
    float env = 0, atk = 0, rel = 0;
    void set (double sr, float atkMs, float relMs)
    {
        atk = std::exp (-1.0f / std::max (1.0f, (float) sr * atkMs * 0.001f));
        rel = std::exp (-1.0f / std::max (1.0f, (float) sr * relMs * 0.001f));
    }
    float process (float x) { x = std::fabs (x); env = x > env ? x + (env - x) * atk : x + (env - x) * rel; return env; }
    void reset() { env = 0; }
};

// Simple feed-forward compressor used by the master sections and the FX compressor.
struct Compressor
{
    EnvFollower det;
    float thrDb = -18, ratio = 4, makeup = 1;
    double sr = 48000;
    void prepare (double s) { sr = s; det.reset(); }
    void set (float thresholdDb, float r, float atkMs, float relMs, float makeupDb)
    {
        thrDb = thresholdDb; ratio = std::max (1.0f, r); makeup = dbToGain (makeupDb); det.set (sr, atkMs, relMs);
    }
    void process (float& l, float& r)
    {
        const float e = det.process (std::max (std::fabs (l), std::fabs (r)));
        const float over = gainToDb (e) - thrDb;
        const float gr = over > 0.0f ? -over * (1.0f - 1.0f / ratio) : 0.0f;
        const float g = dbToGain (gr) * makeup;
        l *= g; r *= g;
    }
};

// Tiny spin lock used to hand edited shapes (envelopes, steps, mod matrix) from the GUI to the audio thread.
// The audio thread only ever try_locks, so it never waits.
struct SpinLock
{
    std::atomic_flag f = ATOMIC_FLAG_INIT;
    void lock()     { while (f.test_and_set (std::memory_order_acquire)) {} }
    bool try_lock() { return ! f.test_and_set (std::memory_order_acquire); }
    void unlock()   { f.clear (std::memory_order_release); }
};

template <typename T>
struct Handoff     // GUI writes, audio thread picks up the latest copy when it can
{
    void write (const T& v)       { lock.lock(); shared = v; ++version; lock.unlock(); }
    T readCopy()                  { lock.lock(); T v = shared; lock.unlock(); return v; }   // GUI side
    bool pull (T& dest)           // audio side: true if a newer value was copied
    {
        if (version.load (std::memory_order_acquire) == seen) return false;
        if (! lock.try_lock()) return false;
        dest = shared; seen = version.load(); lock.unlock();
        return true;
    }
private:
    SpinLock lock;
    T shared {};
    std::atomic<uint32_t> version { 1 };
    uint32_t seen = 0;
};
} // namespace sc
