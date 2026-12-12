#pragma once

#include "PluginProcessor.h"
#include "ui/Rack.h"

namespace golum::ui
{
// Live XY view of the output (L = x, R = y) over the ideal ORBIT A polygon.
class OrbitScope final : public juce::Component, private juce::Timer
{
public:
    explicit OrbitScope (GolumProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    int findOrbitSlot() const;
    float slotValue (int slot, int k) const;

    GolumProcessor& proc;
    float gainFollower = 1.0f, spinAngle = 0.0f;
};

class Header final : public juce::Component, private juce::Timer
{
public:
    explicit Header (GolumProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void step (int delta);
    juce::Rectangle<int> presetArea() const;

    GolumProcessor& proc;
    int lastSeen = -1;
    std::array<float, golum::SynthEngine::numVoices> voiceLevels {};
};

// Fixed logical canvas; the editor scales it uniformly.
class Canvas final : public juce::Component
{
public:
    static constexpr int width = 1360, height = 724;

    explicit Canvas (GolumProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Header header;
    OrbitScope scope;
    PinField pins;
    Rack rack;
    juce::OwnedArray<Module> row2;
    juce::MidiKeyboardComponent keyboard;
};
} // namespace golum::ui

class GolumEditor final : public juce::AudioProcessorEditor
{
public:
    explicit GolumEditor (GolumProcessor&);
    ~GolumEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (golum::ui::paper); }

private:
    golum::ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 900 };
    golum::ui::Canvas canvas;
};
