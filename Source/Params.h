#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "Slots.h"

namespace golum
{
// ── Patch field ──────────────────────────────────────────────────────────────
// 8 sources x 14 destinations: two targets for each rack slot (whatever module
// is loaded there), plus global PITCH and LEVEL.
constexpr int numSources = 8;
constexpr int numDests   = numSlots * 2 + 2;
constexpr int dstPitch   = numSlots * 2;
constexpr int dstLevel   = numSlots * 2 + 1;

enum Source { srcEnv2, srcLfo1, srcLfo2, srcChaos, srcVelo, srcKey, srcWheel, srcRand };

inline const std::array<const char*, numSources> sourceIds  { "ENV2", "LFO1", "LFO2", "CHAOS", "VELO", "KEY", "WHEEL", "RAND" };
inline const std::array<const char*, numSources> sourceNames{ "ENV 2", "LFO 1", "LFO 2", "CHAOS", "VELO", "KEY", "WHEEL", "RAND" };

inline juce::String destId (int d)
{
    if (d == dstPitch) return "PITCH";
    if (d == dstLevel) return "LEVEL";
    return "S" + juce::String (d / 2 + 1) + (d % 2 == 0 ? "A" : "B");
}
inline int slotDest (int slot, int target) { return slot * 2 + target; }
inline juce::String matrixId (int s, int d) { return juce::String ("M_") + sourceIds[(size_t) s] + "_" + destId (d); }

namespace id
{
    #define GOLUM_PARAM(name) inline constexpr const char* name = #name;
    GOLUM_PARAM (ENV1_A) GOLUM_PARAM (ENV1_D) GOLUM_PARAM (ENV1_S) GOLUM_PARAM (ENV1_R)
    GOLUM_PARAM (ENV2_A) GOLUM_PARAM (ENV2_D) GOLUM_PARAM (ENV2_S) GOLUM_PARAM (ENV2_R)
    GOLUM_PARAM (LFO1_RATE) GOLUM_PARAM (LFO1_SHAPE) GOLUM_PARAM (LFO2_RATE) GOLUM_PARAM (LFO2_SHAPE)
    GOLUM_PARAM (CHAOS_RATE) GOLUM_PARAM (CHAOS_TURB)
    GOLUM_PARAM (DLY_TIME) GOLUM_PARAM (DLY_FB) GOLUM_PARAM (DLY_MIX) GOLUM_PARAM (SPREAD)
    GOLUM_PARAM (GLIDE) GOLUM_PARAM (VOLUME) GOLUM_PARAM (MODE)
    #undef GOLUM_PARAM
}

inline const juce::StringArray voiceModes { "POLY", "MONO" };
inline const juce::StringArray lfoShapes { "SINE", "TRI", "SAW", "SQUARE", "S+H" };
juce::StringArray slotTypeNames();

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace golum
