#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace golum
{
// ── Modulation matrix ────────────────────────────────────────────────────────
// The patch field of GOLUM: 8 sources x 12 destinations. Every crossing is a
// pin with a bipolar depth and is a regular, automatable host parameter.
constexpr int numSources = 8;
constexpr int numDests   = 12;

enum Source { srcEnv2, srcLfo1, srcLfo2, srcChaos, srcVelo, srcKey, srcWheel, srcRand };
enum Dest   { dstAPitch, dstASides, dstARot, dstBPitch, dstBSides, dstFm,
              dstCutoff, dstReso, dstBody, dstMaterial, dstFold, dstLevel };

inline const std::array<const char*, numSources> sourceIds  { "ENV2", "LFO1", "LFO2", "CHAOS", "VELO", "KEY", "WHEEL", "RAND" };
inline const std::array<const char*, numSources> sourceNames{ "ENV 2", "LFO 1", "LFO 2", "CHAOS", "VELO", "KEY", "WHEEL", "RAND" };
inline const std::array<const char*, numDests> destIds  { "APITCH", "ASIDES", "AROT", "BPITCH", "BSIDES", "FM",
                                                          "CUTOFF", "RESO", "BODY", "MATERIAL", "FOLD", "LEVEL" };
inline const std::array<const char*, numDests> destNames{ "A PITCH", "A SIDES", "A ROT", "B PITCH", "B SIDES", "FM",
                                                          "CUTOFF", "RESO", "BODY", "MATTER", "FOLD", "LEVEL" };
// Short column labels for the pin field.
inline const std::array<const char*, numDests> destShort{ "A\xc2\xb7P", "A\xc2\xb7S", "A\xc2\xb7R", "B\xc2\xb7P", "B\xc2\xb7S", "FM",
                                                          "CUT", "RES", "BDY", "MAT", "FLD", "LVL" };

inline juce::String matrixId (int s, int d) { return juce::String ("M_") + sourceIds[(size_t) s] + "_" + destIds[(size_t) d]; }

namespace id
{
    #define GOLUM_PARAM(name) inline constexpr const char* name = #name;
    GOLUM_PARAM (A_SIDES) GOLUM_PARAM (A_TEETH) GOLUM_PARAM (A_ROT) GOLUM_PARAM (A_OCT) GOLUM_PARAM (A_TUNE) GOLUM_PARAM (A_FM) GOLUM_PARAM (A_LEVEL) GOLUM_PARAM (A_SWARM)
    GOLUM_PARAM (B_SIDES) GOLUM_PARAM (B_TEETH) GOLUM_PARAM (B_ROT) GOLUM_PARAM (B_OCT) GOLUM_PARAM (B_TUNE) GOLUM_PARAM (B_LEVEL)
    GOLUM_PARAM (NOISE_LEVEL) GOLUM_PARAM (NOISE_COLOR)
    GOLUM_PARAM (FLT_CUTOFF) GOLUM_PARAM (FLT_RESO) GOLUM_PARAM (FLT_MORPH) GOLUM_PARAM (FLT_DRIVE) GOLUM_PARAM (FLT_KEY)
    GOLUM_PARAM (BODY_MIX) GOLUM_PARAM (BODY_MATERIAL) GOLUM_PARAM (BODY_DECAY) GOLUM_PARAM (BODY_BRIGHT)
    GOLUM_PARAM (FOLD_AMT) GOLUM_PARAM (FOLD_SYM)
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

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace golum
