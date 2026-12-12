#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

GolumProcessor::GolumProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "GOLUM", golum::createLayout()),
      engine (state)
{
    for (auto& s : scopeL) s.store (0.0f);
    for (auto& s : scopeR) s.store (0.0f);
    golum::applyPreset (golum::factoryPresets().front(), state);
}

bool GolumProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet().isDisabled();
}

void GolumProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.getLatencySamples());
    keyboardState.reset();
}

void GolumProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // Merge notes played on the on-screen / computer keyboard.
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    engine.process (buffer, midi);

    if (buffer.getNumChannels() >= 2)
    {
        const float* L = buffer.getReadPointer (0);
        const float* R = buffer.getReadPointer (1);
        int w = scopeWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            scopeL[(size_t) w].store (L[i], std::memory_order_relaxed);
            scopeR[(size_t) w].store (R[i], std::memory_order_relaxed);
            w = (w + 1) % scopeSize;
        }
        scopeWrite.store (w, std::memory_order_release);
    }
}

int GolumProcessor::getNumPrograms() { return (int) golum::factoryPresets().size(); }

void GolumProcessor::setCurrentProgram (int index)
{
    const auto& presets = golum::factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;
    currentProgram = index;
    golum::applyPreset (presets[(size_t) index], state);
    ++presetChanged;
}

const juce::String GolumProcessor::getProgramName (int index)
{
    const auto& presets = golum::factoryPresets();
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? presets[(size_t) index].name : juce::String();
}

void GolumProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("program", currentProgram, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, dest);
}

void GolumProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            state.replaceState (tree);
            ++presetChanged;
        }
}

juce::AudioProcessorEditor* GolumProcessor::createEditor() { return new GolumEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GolumProcessor(); }
