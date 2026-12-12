#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>

namespace golum::dsp
{
constexpr float pi    = 3.14159265358979f;
constexpr float twoPi = 6.28318530717959f;

inline float clamp (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline float lerp  (float a, float b, float t)   { return a + (b - a) * t; }
inline float fastTanh (float x)
{
    x = clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// ── Random ───────────────────────────────────────────────────────────────────
struct Rng
{
    uint32_t state = 0x9E3779B9u;
    float nextBipolar() noexcept
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) (int32_t) state * (1.0f / 2147483648.0f);
    }
    float nextUnipolar() noexcept { return 0.5f * (nextBipolar() + 1.0f); }
};

// ── ORBIT: polygonal oscillator ──────────────────────────────────────────────
// A point travels around the perimeter of an n-sided polygon (n continuous).
// Its x / y projections are two waveforms 90° apart, which GOLUM sends to the
// left / right channels. Fractional n breaks the cycle symmetry and produces
// the characteristic shimmering, inharmonic edge; "teeth" pushes the vertices
// outward into star-like spikes.
struct OrbitOsc
{
    double phase = 0.0;

    void reset (double p = 0.0) noexcept { phase = p; }

    inline void tick (double inc, float sides, float teeth, float rotC, float rotS, float& outX, float& outY) noexcept
    {
        phase += inc;
        phase -= std::floor (phase);

        const float ph    = (float) phase;
        const float theta = twoPi * ph;
        float x, y;

        if (sides >= 11.95f)                       // "circle": a pure sine pair
        {
            x = std::cos (theta);
            y = std::sin (theta);
        }
        else
        {
            const float halfAngle = pi / sides;
            const float t   = std::min (teeth * 0.5f, 1.47f - halfAngle);
            const float seg = ph * sides - std::floor (ph * sides);
            const float arg = 2.0f * halfAngle * seg - halfAngle + std::max (0.0f, t);
            const float r   = std::cos (halfAngle + std::max (0.0f, t)) / std::cos (arg);
            x = r * std::cos (theta);
            y = r * std::sin (theta);
        }

        outX = x * rotC - y * rotS;
        outY = x * rotS + y * rotC;
    }
};

// ── Zero-delay-feedback state variable filter (Simper / Cytomic) ─────────────
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    float k = 2.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void setByK (float fc, float fs, float damping) noexcept
    {
        const float g = std::tan (pi * clamp (fc, 5.0f, fs * 0.47f) / fs);
        k  = damping;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void set (float fc, float fs, float resonance) noexcept { setByK (fc, fs, 2.0f - 1.97f * clamp (resonance, 0.0f, 1.0f)); }

    inline void tick (float v0, float& lp, float& bp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        bp = v1;
        hp = v0 - k * v1 - v2;
    }

    inline float bandNormalised (float v0) noexcept
    {
        float lp, bp, hp;
        tick (v0, lp, bp, hp);
        return k * bp;
    }
};

// ── BODY: modal resonator ────────────────────────────────────────────────────
// Six tuned resonant modes whose frequency ratios morph continuously from an
// ideal string, through wood and a free bar, to a bell / membrane.
struct ModalBody
{
    static constexpr int numModes = 6;
    std::array<Svf, numModes> modes;
    std::array<float, numModes> gains {};
    std::array<bool,  numModes> live  {};

    void reset() noexcept { for (auto& m : modes) m.reset(); }

    static void ratiosFor (float material, std::array<float, numModes>& out) noexcept
    {
        static constexpr float table[4][numModes] = {
            { 1.0f, 2.0f,   3.0f,   4.0f,   5.0f,    6.0f   },   // string
            { 1.0f, 2.01f,  3.87f,  5.42f,  7.11f,   9.37f  },   // wood (marimba-ish)
            { 1.0f, 2.756f, 5.404f, 8.933f, 13.344f, 18.64f },   // free bar
            { 1.0f, 1.594f, 2.136f, 2.296f, 2.653f,  2.918f },   // bell / membrane
        };
        const float pos = clamp (material, 0.0f, 1.0f) * 3.0f;
        const int   i0  = std::min (2, (int) pos);
        const float f   = pos - (float) i0;
        for (int m = 0; m < numModes; ++m)
            out[(size_t) m] = lerp (table[i0][m], table[i0 + 1][m], f);
    }

    void configure (float f0, float fs, float material, float decay, float bright) noexcept
    {
        std::array<float, numModes> ratios;
        ratiosFor (material, ratios);
        const float t60 = 0.03f * std::pow (150.0f, clamp (decay, 0.0f, 1.0f));   // 30 ms … 4.5 s
        for (int m = 0; m < numModes; ++m)
        {
            const float f = f0 * ratios[(size_t) m];
            live[(size_t) m] = f < fs * 0.45f;
            if (! live[(size_t) m])
                continue;
            const float modeT60 = t60 / (1.0f + (float) m * (1.0f - bright) * 1.5f);
            const float q = std::max (0.7f, pi * f * modeT60 / 6.91f);
            modes[(size_t) m].setByK (f, fs, 1.0f / q);
            const float tilt = std::pow (0.35f + 0.65f * bright, (float) m);
            gains[(size_t) m] = tilt * (0.6f + 0.2f * std::sqrt (q));
        }
    }

    inline float tick (float x) noexcept
    {
        float sum = 0.0f;
        for (int m = 0; m < numModes; ++m)
            if (live[(size_t) m])
                sum += gains[(size_t) m] * modes[(size_t) m].bandNormalised (x);
        return sum;
    }
};

// ── ADSR envelope (analogue-style exponential segments) ──────────────────────
struct Adsr
{
    enum class Stage { idle, attack, decay, sustain, release };
    Stage stage = Stage::idle;
    float value = 0.0f;
    float aCoef = 0.0f, dCoef = 0.0f, rCoef = 0.0f, sustain = 1.0f;

    static float coef (float seconds, float fs) noexcept { return 1.0f - std::exp (-4.6f / std::max (1.0f, seconds * fs)); }

    void set (float a, float d, float s, float r, float fs) noexcept
    {
        aCoef = 1.0f - std::exp (-1.2f / std::max (1.0f, a * fs));
        dCoef = coef (d, fs);
        rCoef = coef (r, fs);
        sustain = s;
    }

    void noteOn()  noexcept { stage = Stage::attack; }
    void noteOff() noexcept { if (stage != Stage::idle) stage = Stage::release; }
    void kill()    noexcept { stage = Stage::idle; value = 0.0f; }
    bool isActive() const noexcept { return stage != Stage::idle; }

    inline float tick() noexcept
    {
        switch (stage)
        {
            case Stage::attack:
                value += (1.5f - value) * aCoef;
                if (value >= 1.0f) { value = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                value += (sustain - value) * dCoef;
                break;
            case Stage::sustain:
                break;
            case Stage::release:
                value += (0.0f - value) * rCoef;
                if (value < 1.0e-5f) { value = 0.0f; stage = Stage::idle; }
                break;
            case Stage::idle:
                break;
        }
        return value;
    }
};

// ── LFO ──────────────────────────────────────────────────────────────────────
struct Lfo
{
    float phase = 0.0f, held = 0.0f;
    Rng rng;

    float advance (float hz, float seconds, int shape) noexcept
    {
        phase += hz * seconds;
        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            held = rng.nextBipolar();
        }
        switch (shape)
        {
            case 0:  return std::sin (twoPi * phase);
            case 1:  return 1.0f - 4.0f * std::abs (phase - 0.5f);
            case 2:  return 1.0f - 2.0f * phase;
            case 3:  return phase < 0.5f ? 1.0f : -1.0f;
            default: return held;
        }
    }
};

// ── CHAOS: Lorenz attractor as a modulation source ───────────────────────────
struct Chaos
{
    double x = 0.1, y = 0.0, z = 0.0;
    float  smoothed = 0.0f;

    float advance (float rate, float turbulence, float seconds) noexcept
    {
        const double speed = 0.05 + (double) (rate * rate) * 6.0;
        const double rho   = 20.0 + 25.0 * (double) turbulence;
        const int    steps = 4;
        const double dt    = std::min (0.004, speed * (double) seconds / steps);
        for (int i = 0; i < steps; ++i)
        {
            const double dx = 10.0 * (y - x);
            const double dy = x * (rho - z) - y;
            const double dz = x * y - (8.0 / 3.0) * z;
            x += dx * dt; y += dy * dt; z += dz * dt;
        }
        if (! std::isfinite (x) || std::abs (x) > 1.0e3) { x = 0.1; y = 0.0; z = 0.0; }
        const float target = clamp ((float) x / 20.0f, -1.0f, 1.0f);
        smoothed += (target - smoothed) * 0.2f;
        return smoothed;
    }
};

// ── DC blocker ───────────────────────────────────────────────────────────────
struct DcBlocker
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.9995f;
    void reset() noexcept { x1 = y1 = 0.0f; }
    inline float tick (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};
} // namespace golum::dsp
