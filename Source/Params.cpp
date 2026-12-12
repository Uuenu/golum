#include "Params.h"

namespace golum
{
using namespace juce;
using APF = AudioParameterFloat;

namespace
{
    String fmt (float v, int decimals, const String& unit = {})
    {
        return String (v, decimals) + (unit.isEmpty() ? String() : " " + unit);
    }

    NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    AudioParameterFloatAttributes withText (std::function<String (float, int)> f)
    {
        return AudioParameterFloatAttributes().withStringFromValueFunction (std::move (f));
    }

    auto pct()     { return withText ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }); }
    auto bipct()   { return withText ([] (float v, int) { auto i = roundToInt (v * 100.0f); return (i > 0 ? "+" : "") + String (i); }); }
    auto seconds() { return withText ([] (float v, int) { return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : fmt (v, 2, "s"); }); }
    auto hertz()   { return withText ([] (float v, int) { return v < 1000.0f ? fmt (v, v < 10.0f ? 2 : 0, "Hz") : fmt (v / 1000.0f, 2, "kHz"); }); }
}

StringArray slotTypeNames()
{
    StringArray names;
    for (const auto& t : slotTypes()) names.add (t.name);
    return names;
}

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto add = [&p] (const char* pid, const String& name, NormalisableRange<float> range, float def, AudioParameterFloatAttributes attr)
    {
        p.push_back (std::make_unique<APF> (ParameterID { pid, 1 }, name, range, def, attr));
    };

    // RACK slots: a type selector and eight generic, type-interpreted controls each.
    for (int slot = 0; slot < numSlots; ++slot)
    {
        const int defType = (int) defaultRack[(size_t) slot];
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { slotTypeId (slot), 1 },
                         "Slot " + String (slot + 1) + " Type", slotTypeNames(), defType));
        const auto& spec = typeSpec (defType);
        for (int k = 0; k < paramsPerSlot; ++k)
        {
            const float def = k < spec.numParams ? realToNorm (spec.params[(size_t) k], spec.params[(size_t) k].def) : 0.0f;
            add (slotParamId (slot, k).toRawUTF8(), "Slot " + String (slot + 1) + " Control " + String (k + 1),
                 { 0.0f, 1.0f }, def, pct());
        }
    }

    auto envTime = [] { return skewed (0.001f, 10.0f, 0.4f); };
    add (id::ENV1_A, "Amp Attack",  envTime(), 0.005f, seconds());
    add (id::ENV1_D, "Amp Decay",   envTime(), 0.35f, seconds());
    add (id::ENV1_S, "Amp Sustain", { 0.0f, 1.0f }, 0.8f, pct());
    add (id::ENV1_R, "Amp Release", envTime(), 0.4f, seconds());
    add (id::ENV2_A, "Mod Attack",  envTime(), 0.01f, seconds());
    add (id::ENV2_D, "Mod Decay",   envTime(), 0.6f, seconds());
    add (id::ENV2_S, "Mod Sustain", { 0.0f, 1.0f }, 0.0f, pct());
    add (id::ENV2_R, "Mod Release", envTime(), 0.5f, seconds());

    add (id::LFO1_RATE, "LFO 1 Rate", skewed (0.02f, 30.0f, 2.0f), 2.0f, hertz());
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id::LFO1_SHAPE, 1 }, "LFO 1 Shape", lfoShapes, 0));
    add (id::LFO2_RATE, "LFO 2 Rate", skewed (0.02f, 30.0f, 2.0f), 0.25f, hertz());
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id::LFO2_SHAPE, 1 }, "LFO 2 Shape", lfoShapes, 1));

    add (id::CHAOS_RATE, "Chaos Rate", { 0.0f, 1.0f }, 0.3f, pct());
    add (id::CHAOS_TURB, "Chaos Turbulence", { 0.0f, 1.0f }, 0.5f, pct());

    add (id::DLY_TIME, "Space Time", skewed (0.01f, 1.5f, 0.3f), 0.375f, seconds());
    add (id::DLY_FB,   "Space Feedback", { 0.0f, 0.95f }, 0.35f, pct());
    add (id::DLY_MIX,  "Space Mix", { 0.0f, 1.0f }, 0.15f, pct());
    add (id::SPREAD,   "Stereo Spread", { 0.0f, 1.0f }, 0.6f, pct());

    add (id::GLIDE,  "Glide", skewed (0.0f, 2.0f, 0.2f), 0.0f, seconds());
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id::MODE, 1 }, "Voice Mode", voiceModes, 0));
    add (id::VOLUME, "Volume", { -48.0f, 6.0f }, -6.0f, withText ([] (float v, int) { return fmt (v, 1, "dB"); }));

    for (int s = 0; s < numSources; ++s)
        for (int d = 0; d < numDests; ++d)
            add (matrixId (s, d).toRawUTF8(), String (sourceNames[(size_t) s]) + " > " + destId (d),
                 { -1.0f, 1.0f }, 0.0f, bipct());

    return { p.begin(), p.end() };
}
} // namespace golum
