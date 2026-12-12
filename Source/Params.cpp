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

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto add = [&p] (const char* pid, const String& name, NormalisableRange<float> range, float def, AudioParameterFloatAttributes attr)
    {
        p.push_back (std::make_unique<APF> (ParameterID { pid, 1 }, name, range, def, attr));
    };

    // ORBIT A / B — polygonal oscillators
    auto sidesText = withText ([] (float v, int) { return v >= 11.95f ? String ("CIRCLE") : fmt (v, 2); });
    auto semis     = withText ([] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 2, "st"); });
    auto turns     = withText ([] (float v, int) { return String (roundToInt (v * 360.0f)) + String::fromUTF8 ("\xc2\xb0"); });

    add (id::A_SIDES, "A Sides", { 2.5f, 12.0f }, 4.0f, sidesText);
    add (id::A_TEETH, "A Teeth", { 0.0f, 1.0f }, 0.0f, pct());
    add (id::A_ROT,   "A Rotation", { 0.0f, 1.0f }, 0.0f, turns);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id::A_OCT, 1 }, "A Octave", -3, 3, 0));
    add (id::A_TUNE,  "A Tune", { -12.0f, 12.0f }, 0.0f, semis);
    add (id::A_FM,    "A FM from B", { 0.0f, 1.0f }, 0.0f, pct());
    add (id::A_LEVEL, "A Level", { 0.0f, 1.0f }, 0.8f, pct());
    add (id::A_SWARM, "A Swarm", { 0.0f, 1.0f }, 0.0f, pct());

    add (id::B_SIDES, "B Sides", { 2.5f, 12.0f }, 3.0f, sidesText);
    add (id::B_TEETH, "B Teeth", { 0.0f, 1.0f }, 0.0f, pct());
    add (id::B_ROT,   "B Rotation", { 0.0f, 1.0f }, 0.0f, turns);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id::B_OCT, 1 }, "B Octave", -3, 3, 0));
    add (id::B_TUNE,  "B Tune", { -12.0f, 12.0f }, 0.0f, semis);
    add (id::B_LEVEL, "B Level", { 0.0f, 1.0f }, 0.0f, pct());

    add (id::NOISE_LEVEL, "Noise Level", { 0.0f, 1.0f }, 0.0f, pct());
    add (id::NOISE_COLOR, "Noise Color", { -1.0f, 1.0f }, 0.0f, bipct());

    add (id::FLT_CUTOFF, "Cutoff", skewed (20.0f, 20000.0f, 1000.0f), 6000.0f, hertz());
    add (id::FLT_RESO,   "Resonance", { 0.0f, 1.0f }, 0.15f, pct());
    add (id::FLT_MORPH,  "Filter Morph", { 0.0f, 1.0f }, 0.0f,
         withText ([] (float v, int) { return v < 0.17f ? String ("LP") : v < 0.42f ? String ("LP/BP") : v < 0.58f ? String ("BP")
                                            : v < 0.83f ? String ("BP/HP") : String ("HP"); }));
    add (id::FLT_DRIVE,  "Drive", { 0.0f, 1.0f }, 0.1f, pct());
    add (id::FLT_KEY,    "Key Track", { 0.0f, 1.0f }, 0.5f, pct());

    add (id::BODY_MIX,      "Body Mix", { 0.0f, 1.0f }, 0.0f, pct());
    add (id::BODY_MATERIAL, "Body Material", { 0.0f, 1.0f }, 0.3f,
         withText ([] (float v, int) { return v < 0.25f ? String ("STRING") : v < 0.5f ? String ("WOOD")
                                            : v < 0.75f ? String ("BAR") : String ("BELL"); }));
    add (id::BODY_DECAY,    "Body Decay", { 0.0f, 1.0f }, 0.5f, pct());
    add (id::BODY_BRIGHT,   "Body Bright", { 0.0f, 1.0f }, 0.5f, pct());

    add (id::FOLD_AMT, "Fold", { 0.0f, 1.0f }, 0.0f, pct());
    add (id::FOLD_SYM, "Fold Symmetry", { -1.0f, 1.0f }, 0.0f, bipct());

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
            add (matrixId (s, d).toRawUTF8(), String (sourceNames[(size_t) s]) + " > " + destNames[(size_t) d],
                 { -1.0f, 1.0f }, 0.0f, bipct());

    return { p.begin(), p.end() };
}
} // namespace golum
