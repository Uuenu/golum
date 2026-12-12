#pragma once

#include "PluginProcessor.h"
#include "ui/Components.h"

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
    GolumProcessor& proc;
    std::atomic<float>* sides;
    std::atomic<float>* teeth;
    std::atomic<float>* rot;
    float gainFollower = 1.0f;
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
    juce::OwnedArray<Module> row1, row2;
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
