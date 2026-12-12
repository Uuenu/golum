#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>

namespace golum
{
// ── The RACK ─────────────────────────────────────────────────────────────────
// Six slots, processed left to right. Sources (ORBIT, NOISE) add into the
// running signal; processors transform it. Every slot owns eight generic
// parameters whose meaning depends on the slot's type, so the host sees a
// fixed, automatable parameter set however the rack is configured.
constexpr int numSlots = 6;
constexpr int paramsPerSlot = 8;

enum class SlotType { empty, orbit, noise, filter, body, fold, drive, comb, count };
constexpr int numSlotTypes = (int) SlotType::count;

enum class Fmt { pct, bipct, semis, octave, hz, sides, spin, morph, matter };

struct ParamSpec
{
    const char* label = "";
    float min = 0.0f, max = 1.0f, def = 0.0f, centre = 0.0f;
    Fmt fmt = Fmt::pct;
    float step = 0.0f;
};

struct TypeSpec
{
    const char* name;
    int numParams, columns;
    std::array<ParamSpec, paramsPerSlot> params;
    std::array<int, 2> targetParam;          // which params the patch field can modulate
    std::array<float, 2> targetScale;        // depth at full pin
    std::array<const char*, 2> targetShort;  // column label
};

inline const std::array<TypeSpec, numSlotTypes>& slotTypes()
{
    static const std::array<TypeSpec, numSlotTypes> t {{
        { "EMPTY", 0, 1, {}, { -1, -1 }, { 0, 0 }, { "-", "-" } },
        { "ORBIT", 8, 4, {{
              { "SIDES", 2.5f, 12.0f, 4.0f, 0.0f, Fmt::sides },
              { "TEETH", 0.0f, 1.0f, 0.0f, 0.0f, Fmt::pct },
              { "SPIN", -1.0f, 1.0f, 0.0f, 0.0f, Fmt::spin },
              { "FM \xe2\x86\x90", 0.0f, 1.0f, 0.0f, 0.0f, Fmt::pct },
              { "OCTAVE", -3.0f, 3.0f, 0.0f, 0.0f, Fmt::octave, 1.0f },
              { "TUNE", -12.0f, 12.0f, 0.0f, 0.0f, Fmt::semis },
              { "LEVEL", 0.0f, 1.0f, 0.8f, 0.0f, Fmt::pct },
              { "SWARM", 0.0f, 1.0f, 0.0f, 0.0f, Fmt::pct } }},
          { 0, 3 }, { 6.0f, 1.0f }, { "SID", "FM" } },
        { "NOISE", 2, 1, {{
              { "LEVEL", 0.0f, 1.0f, 0.3f, 0.0f, Fmt::pct },
              { "COLOR", -1.0f, 1.0f, 0.0f, 0.0f, Fmt::bipct } }},
          { 0, 1 }, { 1.0f, 1.0f }, { "LVL", "COL" } },
        { "FILTER", 5, 3, {{
              { "CUTOFF", 20.0f, 20000.0f, 6000.0f, 1000.0f, Fmt::hz },
              { "RESO", 0.0f, 1.0f, 0.15f, 0.0f, Fmt::pct },
              { "MORPH", 0.0f, 1.0f, 0.0f, 0.0f, Fmt::morph },
              { "DRIVE", 0.0f, 1.0f, 0.1f, 0.0f, Fmt::pct },
              { "KEY", 0.0f, 1.0f, 0.5f, 0.0f, Fmt::pct } }},
          { 0, 1 }, { 6.0f, 1.0f }, { "CUT", "RES" } },
        { "BODY", 4, 2, {{
              { "MIX", 0.0f, 1.0f, 0.5f, 0.0f, Fmt::pct },
              { "MATTER", 0.0f, 1.0f, 0.3f, 0.0f, Fmt::matter },
              { "DECAY", 0.0f, 1.0f, 0.5f, 0.0f, Fmt::pct },
              { "BRIGHT", 0.0f, 1.0f, 0.5f, 0.0f, Fmt::pct } }},
          { 0, 1 }, { 1.0f, 1.0f }, { "MIX", "MAT" } },
        { "FOLD", 2, 1, {{
              { "FOLD", 0.0f, 1.0f, 0.3f, 0.0f, Fmt::pct },
              { "SYMM", -1.0f, 1.0f, 0.0f, 0.0f, Fmt::bipct } }},
          { 0, 1 }, { 1.0f, 1.0f }, { "FLD", "SYM" } },
        { "DRIVE", 4, 2, {{
              { "DRIVE", 0.0f, 1.0f, 0.4f, 0.0f, Fmt::pct },
              { "TONE", -1.0f, 1.0f, 0.0f, 0.0f, Fmt::bipct },
              { "ASYM", 0.0f, 1.0f, 0.0f, 0.0f, Fmt::pct },
              { "MIX", 0.0f, 1.0f, 1.0f, 0.0f, Fmt::pct } }},
          { 0, 1 }, { 1.0f, 1.0f }, { "DRV", "TON" } },
        { "COMB", 4, 2, {{
              { "TUNE", -24.0f, 24.0f, 0.0f, 0.0f, Fmt::semis },
              { "FDBK", -1.0f, 1.0f, 0.7f, 0.0f, Fmt::bipct },
              { "DAMP", 0.0f, 1.0f, 0.3f, 0.0f, Fmt::pct },
              { "MIX", 0.0f, 1.0f, 0.5f, 0.0f, Fmt::pct } }},
          { 0, 1 }, { 24.0f, 1.0f }, { "TUN", "FB" } },
    }};
    return t;
}

inline const TypeSpec& typeSpec (int type) { return slotTypes()[(size_t) juce::jlimit (0, numSlotTypes - 1, type)]; }

inline float normToReal (const ParamSpec& p, float n)
{
    n = juce::jlimit (0.0f, 1.0f, n);
    float proportion = n;
    if (p.centre > 0.0f)
    {
        const float skew = std::log (0.5f) / std::log ((p.centre - p.min) / (p.max - p.min));
        proportion = n <= 0.0f ? 0.0f : std::exp (std::log (n) / skew);
    }
    float v = p.min + (p.max - p.min) * proportion;
    if (p.step > 0.0f) v = std::round (v / p.step) * p.step;
    return v;
}

inline float realToNorm (const ParamSpec& p, float v)
{
    float proportion = juce::jlimit (0.0f, 1.0f, (v - p.min) / (p.max - p.min));
    if (p.centre > 0.0f)
    {
        const float skew = std::log (0.5f) / std::log ((p.centre - p.min) / (p.max - p.min));
        proportion = std::pow (proportion, skew);
    }
    return proportion;
}

inline juce::String formatValue (const ParamSpec& p, float v)
{
    using juce::String;
    switch (p.fmt)
    {
        case Fmt::pct:    return String (juce::roundToInt (v * 100.0f)) + " %";
        case Fmt::bipct:  { const int i = juce::roundToInt (v * 100.0f); return (i > 0 ? "+" : "") + String (i); }
        case Fmt::semis:  return (v > 0.0f ? "+" : "") + String (v, 2) + " st";
        case Fmt::octave: { const int i = juce::roundToInt (v); return (i > 0 ? "+" : "") + String (i) + " OCT"; }
        case Fmt::hz:     return v < 1000.0f ? String (juce::roundToInt (v)) + " Hz" : String (v / 1000.0f, 2) + " kHz";
        case Fmt::sides:  return v >= 11.95f ? String ("CIRCLE") : String (v, 2);
        case Fmt::spin:   return std::abs (v) < 0.005f ? String ("STILL") : (v > 0 ? "+" : "-") + String (v * v * 12.0f, 2) + " Hz";
        case Fmt::morph:  return v < 0.17f ? "LP" : v < 0.42f ? "LP/BP" : v < 0.58f ? "BP" : v < 0.83f ? "BP/HP" : "HP";
        case Fmt::matter: return v < 0.25f ? "STRING" : v < 0.5f ? "WOOD" : v < 0.75f ? "BAR" : "BELL";
    }
    return String (v, 2);
}

inline juce::String slotTypeId (int slot)            { return "S" + juce::String (slot + 1) + "_TYPE"; }
inline juce::String slotParamId (int slot, int k)    { return "S" + juce::String (slot + 1) + "_P" + juce::String (k + 1); }

inline const std::array<SlotType, numSlots> defaultRack { SlotType::orbit, SlotType::orbit, SlotType::noise,
                                                          SlotType::filter, SlotType::body, SlotType::fold };
} // namespace golum
