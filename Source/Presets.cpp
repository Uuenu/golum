#include "Presets.h"
#include "Params.h"

namespace golum
{
namespace
{
    std::pair<juce::String, float> pin (Source s, Dest d, float amount) { return { matrixId (s, d), amount }; }
}

const std::vector<Preset>& factoryPresets()
{
    using namespace id;
    static const std::vector<Preset> presets {
        { "INIT", {
            pin (srcEnv2, dstCutoff, 0.35f), pin (srcVelo, dstLevel, 0.3f) } },

        { "DESSAU BELL", {
            { A_SIDES, 5.3f }, { A_TEETH, 0.2f }, { A_FM, 0.35f },
            { B_SIDES, 3.0f }, { B_OCT, 1.0f }, { B_TUNE, 7.0f }, { B_LEVEL, 0.15f },
            { FLT_CUTOFF, 9000.0f }, { FLT_RESO, 0.1f },
            { BODY_MIX, 0.6f }, { BODY_MATERIAL, 0.92f }, { BODY_DECAY, 0.75f }, { BODY_BRIGHT, 0.6f },
            { ENV1_A, 0.002f }, { ENV1_D, 2.5f }, { ENV1_S, 0.0f }, { ENV1_R, 2.0f },
            { ENV2_D, 1.2f }, { DLY_MIX, 0.25f }, { DLY_TIME, 0.42f }, { DLY_FB, 0.45f }, { SPREAD, 0.8f },
            pin (srcEnv2, dstFm, 0.45f), pin (srcVelo, dstLevel, 0.4f), pin (srcRand, dstMaterial, 0.08f) } },

        { "POLYGON BASS", {
            { A_SIDES, 3.0f }, { A_TEETH, 0.3f }, { A_OCT, -1.0f },
            { B_SIDES, 4.0f }, { B_OCT, -2.0f }, { B_LEVEL, 0.6f },
            { FLT_CUTOFF, 260.0f }, { FLT_RESO, 0.45f }, { FLT_DRIVE, 0.5f }, { FLT_KEY, 0.3f },
            { FOLD_AMT, 0.12f },
            { ENV1_A, 0.002f }, { ENV1_D, 0.4f }, { ENV1_S, 0.85f }, { ENV1_R, 0.12f },
            { ENV2_A, 0.002f }, { ENV2_D, 0.25f }, { ENV2_S, 0.0f }, { ENV2_R, 0.2f },
            { GLIDE, 0.05f }, { DLY_MIX, 0.0f }, { SPREAD, 0.2f },
            pin (srcEnv2, dstCutoff, 0.55f), pin (srcEnv2, dstASides, 0.15f), pin (srcVelo, dstFold, 0.25f) } },

        { "GLASS ORBIT", {
            { A_SIDES, 7.5f }, { A_LEVEL, 0.7f }, { B_SIDES, 6.2f }, { B_TUNE, 0.08f }, { B_LEVEL, 0.6f },
            { FLT_CUTOFF, 4000.0f }, { FLT_RESO, 0.2f },
            { BODY_MIX, 0.25f }, { BODY_MATERIAL, 0.15f }, { BODY_DECAY, 0.8f },
            { ENV1_A, 1.2f }, { ENV1_D, 1.0f }, { ENV1_S, 0.85f }, { ENV1_R, 2.5f },
            { LFO1_RATE, 0.15f }, { LFO2_RATE, 0.07f },
            { DLY_MIX, 0.35f }, { DLY_FB, 0.55f }, { DLY_TIME, 0.5f }, { SPREAD, 1.0f },
            pin (srcLfo1, dstARot, 0.5f), pin (srcLfo2, dstASides, 0.25f), pin (srcLfo2, dstBSides, -0.2f),
            pin (srcEnv2, dstCutoff, 0.2f) } },

        { "CHAOS CHOIR", {
            { A_SIDES, 4.4f }, { A_TEETH, 0.15f }, { B_SIDES, 2.9f }, { B_TUNE, 12.0f }, { B_LEVEL, 0.45f },
            { NOISE_LEVEL, 0.15f }, { NOISE_COLOR, -0.5f },
            { FLT_CUTOFF, 1200.0f }, { FLT_RESO, 0.6f }, { FLT_MORPH, 0.5f },
            { BODY_MIX, 0.3f }, { BODY_MATERIAL, 0.5f },
            { ENV1_A, 0.6f }, { ENV1_S, 0.9f }, { ENV1_R, 1.5f },
            { CHAOS_RATE, 0.25f }, { CHAOS_TURB, 0.6f }, { DLY_MIX, 0.3f }, { SPREAD, 0.9f }, { VOLUME, 0.0f },
            pin (srcChaos, dstCutoff, 0.35f), pin (srcChaos, dstASides, 0.3f), pin (srcLfo1, dstReso, 0.1f) } },

        { "FOLD STAB", {
            { A_SIDES, 3.5f }, { FOLD_AMT, 0.3f }, { FOLD_SYM, 0.2f },
            { FLT_CUTOFF, 5000.0f }, { FLT_RESO, 0.25f },
            { ENV1_D, 0.3f }, { ENV1_S, 0.3f }, { ENV1_R, 0.25f },
            { ENV2_D, 0.35f }, { DLY_MIX, 0.2f }, { DLY_TIME, 0.25f },
            pin (srcEnv2, dstFold, 0.5f), pin (srcVelo, dstFold, 0.3f), pin (srcEnv2, dstCutoff, 0.25f) } },

        { "RITUAL DRONE", {
            { A_SIDES, 2.7f }, { A_TEETH, 0.4f }, { A_OCT, -1.0f }, { A_FM, 0.2f },
            { B_SIDES, 2.6f }, { B_OCT, -1.0f }, { B_TUNE, 0.12f }, { B_LEVEL, 0.7f },
            { FLT_CUTOFF, 2500.0f }, { FLT_RESO, 0.3f },
            { BODY_MIX, 0.5f }, { BODY_MATERIAL, 0.7f }, { BODY_DECAY, 0.9f },
            { ENV1_A, 2.0f }, { ENV1_S, 1.0f }, { ENV1_R, 4.0f },
            { LFO1_RATE, 0.4f }, { LFO1_SHAPE, 4.0f }, { CHAOS_RATE, 0.15f },
            { DLY_MIX, 0.3f }, { DLY_FB, 0.7f }, { DLY_TIME, 0.8f }, { SPREAD, 1.0f }, { VOLUME, 0.0f },
            pin (srcChaos, dstFm, 0.3f), pin (srcLfo1, dstBody, 0.3f), pin (srcLfo2, dstARot, 0.6f) } },

        { "STRUCK WOOD", {
            { A_SIDES, 6.0f }, { A_TEETH, 0.6f }, { A_LEVEL, 0.5f },
            { NOISE_LEVEL, 0.8f }, { NOISE_COLOR, 0.3f },
            { FLT_CUTOFF, 12000.0f }, { FLT_RESO, 0.0f },
            { BODY_MIX, 1.0f }, { BODY_MATERIAL, 0.35f }, { BODY_DECAY, 0.55f }, { BODY_BRIGHT, 0.55f },
            { ENV1_A, 0.001f }, { ENV1_D, 0.15f }, { ENV1_S, 0.0f }, { ENV1_R, 0.2f },
            { DLY_MIX, 0.12f }, { DLY_TIME, 0.19f }, { VOLUME, 2.0f },
            pin (srcVelo, dstLevel, 0.6f), pin (srcVelo, dstCutoff, 0.2f), pin (srcRand, dstMaterial, 0.06f) } },
    };
    return presets;
}

void applyPreset (const Preset& preset, juce::AudioProcessorValueTreeState& state)
{
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    for (const auto& [pid, value] : preset.values)
        if (auto* param = state.getParameter (pid))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
}
} // namespace golum
