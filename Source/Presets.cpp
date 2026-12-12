#include "Presets.h"
#include "Params.h"
#include <map>

namespace golum
{
namespace legacy
{
    // v0.1 had a fixed signal chain. Presets are still written in its terms and
    // translated onto the default rack: 1 ORBIT (old B) · 2 ORBIT (old A, FM from 1)
    // · 3 NOISE · 4 FILTER · 5 BODY · 6 FOLD.
    #define L(name) inline constexpr const char* name = #name;
    L (A_SIDES) L (A_TEETH) L (A_ROT) L (A_OCT) L (A_TUNE) L (A_FM) L (A_LEVEL) L (A_SWARM)
    L (B_SIDES) L (B_TEETH) L (B_ROT) L (B_OCT) L (B_TUNE) L (B_LEVEL)
    L (NOISE_LEVEL) L (NOISE_COLOR)
    L (FLT_CUTOFF) L (FLT_RESO) L (FLT_MORPH) L (FLT_DRIVE) L (FLT_KEY)
    L (BODY_MIX) L (BODY_MATERIAL) L (BODY_DECAY) L (BODY_BRIGHT)
    L (FOLD_AMT) L (FOLD_SYM)
    #undef L
    using namespace id;

    enum LDest { dstAPitch, dstASides, dstARot, dstBPitch, dstBSides, dstFm,
                 dstCutoff, dstReso, dstBody, dstMaterial, dstFold, dstLevelOld };

    struct SlotRef { int slot, param; };
    const std::map<juce::String, SlotRef>& slotMap()
    {
        static const std::map<juce::String, SlotRef> m {
            { A_SIDES, { 1, 0 } }, { A_TEETH, { 1, 1 } }, { A_FM, { 1, 3 } }, { A_OCT, { 1, 4 } }, { A_TUNE, { 1, 5 } },
            { A_LEVEL, { 1, 6 } }, { A_SWARM, { 1, 7 } },
            { B_SIDES, { 0, 0 } }, { B_TEETH, { 0, 1 } }, { B_OCT, { 0, 4 } }, { B_TUNE, { 0, 5 } }, { B_LEVEL, { 0, 6 } },
            { NOISE_LEVEL, { 2, 0 } }, { NOISE_COLOR, { 2, 1 } },
            { FLT_CUTOFF, { 3, 0 } }, { FLT_RESO, { 3, 1 } }, { FLT_MORPH, { 3, 2 } }, { FLT_DRIVE, { 3, 3 } }, { FLT_KEY, { 3, 4 } },
            { BODY_MIX, { 4, 0 } }, { BODY_MATERIAL, { 4, 1 } }, { BODY_DECAY, { 4, 2 } }, { BODY_BRIGHT, { 4, 3 } },
            { FOLD_AMT, { 5, 0 } }, { FOLD_SYM, { 5, 1 } },
        };
        return m;
    }

    int translateDest (int d)
    {
        switch (d)
        {
            case dstAPitch: case dstBPitch: return golum::dstPitch;
            case dstASides:   return slotDest (1, 0);
            case dstBSides:   return slotDest (0, 0);
            case dstFm:       return slotDest (1, 1);
            case dstCutoff:   return slotDest (3, 0);
            case dstReso:     return slotDest (3, 1);
            case dstBody:     return slotDest (4, 0);
            case dstMaterial: return slotDest (4, 1);
            case dstFold:     return slotDest (5, 0);
            case dstLevelOld: return golum::dstLevel;
            default:          return -1;   // rotation: handled as SPIN
        }
    }
}

namespace
{
    std::pair<juce::String, float> pin (Source s, legacy::LDest d, float amount)
    {
        return { "PIN:" + juce::String ((int) s) + ":" + juce::String ((int) d), amount };
    }

    void setReal (juce::AudioProcessorValueTreeState& state, const juce::String& pid, float value)
    {
        if (auto* p = state.getParameter (pid))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    void setSlotReal (juce::AudioProcessorValueTreeState& state, int slot, int k, float value)
    {
        const int type = (int) state.getParameterRange (slotTypeId (slot)).convertFrom0to1 (state.getParameter (slotTypeId (slot))->getValue());
        const auto& spec = typeSpec (type);
        if (k < spec.numParams)
            if (auto* p = state.getParameter (slotParamId (slot, k)))
                p->setValueNotifyingHost (realToNorm (spec.params[(size_t) k], value));
    }
}

const std::vector<Preset>& factoryPresets()
{
    using namespace legacy;
    static const std::vector<Preset> presets {
        { "INIT", {
            pin (srcEnv2, dstCutoff, 0.35f), pin (srcVelo, dstLevelOld, 0.3f) } },

        { "DESSAU BELL", {
            { A_SIDES, 5.3f }, { A_TEETH, 0.2f }, { A_FM, 0.35f },
            { B_SIDES, 3.0f }, { B_OCT, 1.0f }, { B_TUNE, 7.0f }, { B_LEVEL, 0.15f },
            { FLT_CUTOFF, 9000.0f }, { FLT_RESO, 0.1f },
            { BODY_MIX, 0.6f }, { BODY_MATERIAL, 0.92f }, { BODY_DECAY, 0.75f }, { BODY_BRIGHT, 0.6f },
            { ENV1_A, 0.002f }, { ENV1_D, 2.5f }, { ENV1_S, 0.0f }, { ENV1_R, 2.0f },
            { ENV2_D, 1.2f }, { DLY_MIX, 0.25f }, { DLY_TIME, 0.42f }, { DLY_FB, 0.45f }, { SPREAD, 0.8f },
            pin (srcEnv2, dstFm, 0.45f), pin (srcVelo, dstLevelOld, 0.4f), pin (srcRand, dstMaterial, 0.08f) } },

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
            pin (srcVelo, dstLevelOld, 0.6f), pin (srcVelo, dstCutoff, 0.2f), pin (srcRand, dstMaterial, 0.06f) } },

        // ── RAGE pack: built for Carti-style type beats (~150 BPM; 0.2 s = 1/8, 0.3 s = dotted 1/8) ──
        { "NOSFERATU", {
            { A_SIDES, 3.0f }, { A_TEETH, 0.35f }, { A_SWARM, 0.75f },
            { B_SIDES, 3.0f }, { B_OCT, 1.0f }, { B_TUNE, 0.1f }, { B_LEVEL, 0.3f },
            { FLT_CUTOFF, 6500.0f }, { FLT_RESO, 0.15f }, { FLT_DRIVE, 0.6f }, { FLT_KEY, 0.3f }, { FOLD_AMT, 0.12f },
            { ENV1_A, 0.003f }, { ENV1_D, 0.3f }, { ENV1_S, 0.9f }, { ENV1_R, 0.3f },
            { DLY_MIX, 0.3f }, { DLY_TIME, 0.3f }, { DLY_FB, 0.4f }, { SPREAD, 1.0f }, { VOLUME, -4.0f },
            pin (srcVelo, dstCutoff, 0.15f), pin (srcEnv2, dstCutoff, 0.2f) }, "RAGE" },

        { "BLOODLINE", {
            { A_SIDES, 2.8f }, { A_TEETH, 0.5f }, { A_OCT, -1.0f }, { A_SWARM, 0.6f },
            { B_SIDES, 4.0f }, { B_LEVEL, 0.4f },
            { FLT_CUTOFF, 3500.0f }, { FLT_RESO, 0.3f }, { FLT_DRIVE, 0.8f },
            { FOLD_AMT, 0.3f }, { FOLD_SYM, 0.25f },
            { ENV1_A, 0.004f }, { ENV1_S, 1.0f }, { ENV1_R, 0.35f }, { ENV2_D, 0.4f },
            { LFO1_RATE, 5.5f }, { DLY_MIX, 0.25f }, { DLY_TIME, 0.4f }, { SPREAD, 0.9f }, { VOLUME, -6.0f },
            pin (srcEnv2, dstFold, 0.3f), pin (srcLfo1, dstAPitch, 0.004f) }, "RAGE" },

        { "VAMP SIREN", {
            { A_SIDES, 4.2f }, { A_SWARM, 0.4f }, { MODE, 1.0f }, { GLIDE, 0.12f },
            { FLT_CUTOFF, 8000.0f }, { FLT_DRIVE, 0.3f },
            { ENV1_A, 0.01f }, { ENV1_S, 1.0f }, { ENV1_R, 0.4f },
            { ENV2_A, 0.001f }, { ENV2_D, 0.15f }, { ENV2_S, 0.0f },
            { LFO1_RATE, 5.0f }, { DLY_MIX, 0.35f }, { DLY_FB, 0.5f }, { DLY_TIME, 0.3f }, { SPREAD, 0.8f }, { VOLUME, -1.0f },
            pin (srcLfo1, dstAPitch, 0.012f), pin (srcEnv2, dstAPitch, -0.08f) }, "RAGE" },

        { "808 SLIDE", {
            { A_SIDES, 12.0f }, { A_OCT, -1.0f }, { A_LEVEL, 1.0f }, { MODE, 1.0f }, { GLIDE, 0.09f },
            { FLT_CUTOFF, 3000.0f }, { FLT_RESO, 0.0f }, { FLT_KEY, 0.0f }, { FLT_DRIVE, 0.55f }, { FOLD_AMT, 0.1f },
            { ENV1_A, 0.001f }, { ENV1_D, 1.5f }, { ENV1_S, 0.75f }, { ENV1_R, 0.25f },
            { ENV2_A, 0.001f }, { ENV2_D, 0.05f }, { ENV2_S, 0.0f }, { ENV2_R, 0.05f },
            { DLY_MIX, 0.0f }, { SPREAD, 0.0f }, { VOLUME, 0.0f },
            pin (srcEnv2, dstAPitch, 0.5f) }, "RAGE" },

        { "808 BLOWN", {
            { A_SIDES, 3.6f }, { A_TEETH, 0.2f }, { A_OCT, -1.0f }, { A_LEVEL, 1.0f }, { MODE, 1.0f }, { GLIDE, 0.08f },
            { FLT_CUTOFF, 1800.0f }, { FLT_RESO, 0.1f }, { FLT_KEY, 0.0f }, { FLT_DRIVE, 0.9f },
            { FOLD_AMT, 0.4f }, { FOLD_SYM, 0.3f },
            { ENV1_A, 0.001f }, { ENV1_D, 1.2f }, { ENV1_S, 0.7f }, { ENV1_R, 0.2f },
            { ENV2_A, 0.001f }, { ENV2_D, 0.06f }, { ENV2_S, 0.0f }, { ENV2_R, 0.05f },
            { DLY_MIX, 0.0f }, { SPREAD, 0.0f }, { VOLUME, -2.0f },
            pin (srcEnv2, dstAPitch, 0.5f), pin (srcEnv2, dstFold, 0.2f) }, "RAGE" },

        { "BLOOD BELL", {
            { A_SIDES, 5.2f }, { A_TEETH, 0.25f }, { A_FM, 0.3f }, { B_SIDES, 3.0f }, { B_OCT, 2.0f },
            { FLT_CUTOFF, 10000.0f },
            { BODY_MIX, 0.55f }, { BODY_MATERIAL, 0.93f }, { BODY_DECAY, 0.6f }, { BODY_BRIGHT, 0.7f },
            { ENV1_A, 0.001f }, { ENV1_D, 1.2f }, { ENV1_S, 0.0f }, { ENV1_R, 1.0f }, { ENV2_D, 0.3f },
            { DLY_MIX, 0.35f }, { DLY_TIME, 0.3f }, { DLY_FB, 0.45f }, { SPREAD, 0.9f },
            pin (srcEnv2, dstFm, 0.4f), pin (srcVelo, dstLevelOld, 0.3f) }, "RAGE" },

        { "TWINKLE ARP", {
            { A_SIDES, 6.0f }, { A_SWARM, 0.25f },
            { FLT_CUTOFF, 1800.0f }, { FLT_RESO, 0.3f },
            { BODY_MIX, 0.3f }, { BODY_MATERIAL, 0.3f },
            { ENV1_A, 0.001f }, { ENV1_D, 0.35f }, { ENV1_S, 0.0f }, { ENV1_R, 0.3f },
            { ENV2_A, 0.001f }, { ENV2_D, 0.2f },
            { DLY_MIX, 0.4f }, { DLY_TIME, 0.2f }, { DLY_FB, 0.5f }, { SPREAD, 1.0f }, { VOLUME, 0.0f },
            pin (srcEnv2, dstCutoff, 0.5f), pin (srcVelo, dstCutoff, 0.15f) }, "RAGE" },

        { "GAME OVER", {
            { A_SIDES, 4.0f }, { B_SIDES, 4.0f }, { B_OCT, 1.0f }, { B_LEVEL, 0.25f },
            { MODE, 1.0f }, { GLIDE, 0.03f },
            { FLT_CUTOFF, 20000.0f }, { FLT_RESO, 0.0f }, { FLT_DRIVE, 0.2f },
            { ENV1_A, 0.001f }, { ENV1_D, 0.1f }, { ENV1_S, 0.8f }, { ENV1_R, 0.08f },
            { LFO1_RATE, 6.0f }, { DLY_MIX, 0.2f }, { DLY_TIME, 0.2f }, { SPREAD, 0.5f }, { VOLUME, -2.0f },
            pin (srcLfo1, dstAPitch, 0.005f) }, "RAGE" },

        { "STATIC HALO", {
            { A_SIDES, 9.0f }, { A_SWARM, 0.8f }, { B_SIDES, 7.0f }, { B_OCT, 1.0f }, { B_LEVEL, 0.3f },
            { NOISE_LEVEL, 0.08f }, { NOISE_COLOR, 0.5f },
            { FLT_CUTOFF, 3000.0f }, { FLT_RESO, 0.15f },
            { BODY_MIX, 0.2f }, { BODY_MATERIAL, 0.1f }, { BODY_DECAY, 0.8f },
            { ENV1_A, 1.5f }, { ENV1_S, 1.0f }, { ENV1_R, 3.0f },
            { LFO2_RATE, 0.1f }, { DLY_MIX, 0.45f }, { DLY_FB, 0.6f }, { DLY_TIME, 0.6f }, { SPREAD, 1.0f },
            pin (srcLfo2, dstASides, 0.15f) }, "RAGE" },

        { "VOID CHOIR", {
            { A_SIDES, 4.4f }, { A_TEETH, 0.2f }, { A_OCT, -1.0f }, { A_SWARM, 0.5f },
            { NOISE_LEVEL, 0.2f }, { NOISE_COLOR, -0.4f },
            { FLT_CUTOFF, 900.0f }, { FLT_RESO, 0.55f }, { FLT_MORPH, 0.5f },
            { ENV1_A, 1.0f }, { ENV1_S, 1.0f }, { ENV1_R, 2.5f },
            { CHAOS_RATE, 0.2f }, { DLY_MIX, 0.4f }, { DLY_FB, 0.65f }, { DLY_TIME, 0.8f }, { SPREAD, 1.0f }, { VOLUME, 3.0f },
            pin (srcChaos, dstCutoff, 0.3f) }, "RAGE" },

        { "RAGE STAB", {
            { A_SIDES, 3.2f }, { A_TEETH, 0.3f }, { A_SWARM, 0.9f },
            { B_SIDES, 3.0f }, { B_OCT, 1.0f }, { B_LEVEL, 0.35f },
            { FLT_CUTOFF, 5000.0f }, { FLT_DRIVE, 0.7f }, { FOLD_AMT, 0.25f },
            { ENV1_A, 0.001f }, { ENV1_D, 0.25f }, { ENV1_S, 0.0f }, { ENV1_R, 0.2f }, { ENV2_D, 0.2f },
            { DLY_MIX, 0.3f }, { DLY_TIME, 0.3f }, { DLY_FB, 0.35f }, { SPREAD, 1.0f }, { VOLUME, -5.0f },
            pin (srcEnv2, dstCutoff, 0.3f) }, "RAGE" },

        { "FLATLINE", {
            { A_SIDES, 2.6f }, { A_TEETH, 0.8f }, { A_FM, 0.5f },
            { B_SIDES, 3.5f }, { B_OCT, -1.0f }, { B_LEVEL, 0.2f }, { FOLD_AMT, 0.3f },
            { ENV1_A, 0.01f }, { ENV1_S, 1.0f }, { ENV1_R, 1.5f },
            { LFO1_RATE, 8.0f }, { LFO1_SHAPE, 4.0f }, { CHAOS_RATE, 0.6f },
            { DLY_MIX, 0.5f }, { DLY_FB, 0.7f }, { DLY_TIME, 0.3f }, { SPREAD, 1.0f }, { VOLUME, -6.0f },
            pin (srcChaos, dstAPitch, 0.1f), pin (srcLfo1, dstASides, 0.4f) }, "RAGE" },
    };
    return presets;
}

void applyPreset (const Preset& preset, juce::AudioProcessorValueTreeState& state)
{
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    // v0.1 defaults that differ from a fresh rack
    setSlotReal (state, 0, 0, 3.0f);   // ORBIT 1 sides
    setSlotReal (state, 0, 6, 0.0f);   // ORBIT 1 level
    setSlotReal (state, 2, 0, 0.0f);   // NOISE level
    setSlotReal (state, 4, 0, 0.0f);   // BODY mix
    setSlotReal (state, 5, 0, 0.0f);   // FOLD amount

    for (const auto& [key, value] : preset.values)
    {
        if (key.startsWith ("PIN:"))
        {
            const auto parts = juce::StringArray::fromTokens (key, ":", "");
            const int s = parts[1].getIntValue(), d = parts[2].getIntValue();
            if (d == legacy::dstARot) { setSlotReal (state, 1, 2, value > 0 ? 0.3f : -0.3f); continue; }
            const int nd = legacy::translateDest (d);
            if (nd >= 0) setReal (state, matrixId (s, nd), value);
            continue;
        }
        if (auto it = legacy::slotMap().find (key); it != legacy::slotMap().end())
        {
            setSlotReal (state, it->second.slot, it->second.param, value);
            continue;
        }
        bool handled = false;
        for (int slot = 0; slot < numSlots && ! handled; ++slot)
            for (int k = 0; k < paramsPerSlot && ! handled; ++k)
                if (key == slotParamId (slot, k)) { setSlotReal (state, slot, k, value); handled = true; }
        if (! handled)
            setReal (state, key, value);   // globals, slot types (index), native matrix ids
    }
}
} // namespace golum
