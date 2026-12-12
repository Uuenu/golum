#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "dsp/Dsp.h"

namespace golum
{
// Smoothed snapshot of the parameters, refreshed at control rate.
struct Snapshot
{
    enum Index
    {
        e1a, e1d, e1s, e1r, e2a, e2d, e2s, e2r,
        lfo1Rate, lfo1Shape, lfo2Rate, lfo2Shape,
        chaosRate, chaosTurb,
        dlyTime, dlyFb, dlyMix, spread,
        glide, volume, mode,
        count
    };
    std::array<float, count> v {};
    std::array<int, numSlots> slotType {};
    std::array<std::array<float, paramsPerSlot>, numSlots> slotNorm {};
    std::array<float, numSources * numDests> matrix {};

    float operator[] (Index i) const noexcept { return v[(size_t) i]; }
};

class SynthEngine
{
public:
    static constexpr int numVoices    = 8;
    static constexpr int osFactorLog2 = 1;   // 2x oversampling for the voice section
    static constexpr int controlBlock = 32;  // samples (oversampled) between modulation updates

    explicit SynthEngine (juce::AudioProcessorValueTreeState&);

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>&, const juce::MidiBuffer&);
    int  getLatencySamples() const;

    std::array<std::atomic<float>, numVoices> voiceLevels {};

private:
    // Per-voice state for one rack slot. Every module's state lives here so a
    // slot can change type without allocation.
    struct SlotState
    {
        int type = -1;
        dsp::OrbitOsc osc, swarmUp, swarmDown;
        double spinPhase = 0.0;
        std::array<dsp::Svf, 2> filter;
        std::array<dsp::ModalBody, 2> body;
        std::array<float, 2> noiseLp {}, toneLp {}, combDamp {};
        std::array<std::vector<float>, 2> comb;
        int combWrite = 0;

        // coefficients, refreshed every control block
        double inc = 0.0, upRatio = 1.0, downRatio = 1.0;
        float sides = 4.0f, teeth = 0.0f, rc = 1.0f, rs = 0.0f, fmDepth = 0.0f, level = 0.0f;
        bool  swarm = false; float swarmSide = 0.0f, swarmNorm = 1.0f;
        float color = 0.0f;
        float morph = 0.0f, drive = 1.0f, driveComp = 1.0f, bpGain = 1.0f;
        float mix = 0.0f;
        float foldGain = 1.0f, foldWet = 0.0f, foldBias = 0.0f;
        float drvGain = 1.0f, drvBias = 0.0f, drvOffset = 0.0f, drvMix = 1.0f, tone = 0.0f, toneCoef = 0.2f;
        float combDelay = 100.0f, combFb = 0.0f, combDampCoef = 0.5f, combNorm = 1.0f;

        void resetState (int slotIndex);
    };

    struct Voice
    {
        int   note = -1;
        float velocity = 0.0f, randomValue = 0.0f;
        float pitch = 60.0f;
        bool  gate = false, sustained = false;
        uint64_t age = 0;
        dsp::Adsr env1, env2;
        std::array<SlotState, numSlots> slots;
        float gainSmoothed = 0.0f, gainTarget = 0.0f;

        bool isActive() const noexcept { return env1.isActive(); }
    };

    void readParameters (Snapshot&) const;
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void startVoice (Voice&, int note, float velocity, float glideFrom);
    bool isMono() const noexcept { return target[Snapshot::mode] > 0.5f; }
    void renderOversampled (float* left, float* right, int numSamples);
    void configureVoice (Voice&, float dt, const std::array<float, numSources>& globals);
    void renderVoiceBlock (Voice&, float* left, float* right, int numSamples);
    void processSpace (float* left, float* right, int numSamples);

    juce::AudioProcessorValueTreeState& state;
    std::array<std::atomic<float>*, Snapshot::count> rawParams {};
    std::array<std::atomic<float>*, numSlots> rawSlotType {};
    std::array<std::array<std::atomic<float>*, paramsPerSlot>, numSlots> rawSlotParams {};
    std::array<std::atomic<float>*, numSources * numDests> rawMatrix {};

    Snapshot target, smooth;
    std::array<std::array<float, paramsPerSlot>, numSlots> slotReal {};
    bool firstBlock = true;

    std::array<Voice, numVoices> voices;
    uint64_t voiceCounter = 0;
    bool  sustainPedal = false;
    std::array<int, 16> heldNotes {};
    int   numHeld = 0;
    float pitchBend = 0.0f, modWheel = 0.0f;

    dsp::Lfo lfo1, lfo2;
    dsp::Chaos chaos;
    dsp::Rng rng;
    std::array<dsp::DcBlocker, 2> dc;

    double hostRate = 44100.0, osRate = 88200.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    std::array<std::vector<float>, 2> delayLine;
    int   delayWrite = 0;
    float delaySamplesSmoothed = 0.0f;
    std::array<float, 2> delayDamp {};
    float volumeSmoothed = 0.0f;
};
} // namespace golum
