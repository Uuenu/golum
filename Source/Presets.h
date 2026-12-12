#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace golum
{
struct Preset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;   // parameter id -> real (denormalised) value
    juce::String pack = "FACTORY";
};

const std::vector<Preset>& factoryPresets();

// Resets every parameter to its default, then applies the preset's values.
void applyPreset (const Preset&, juce::AudioProcessorValueTreeState&);
} // namespace golum
