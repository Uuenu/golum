#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "dsp/Dsp.h"

namespace golum
{
// One snapshot of every continuous parameter, smoothed at control rate.
struct Snapshot
{
    enum Index
    {
        aSides, aTeeth, aRot, aOct, aTune, aFm, aLevel,
        bSides, bTeeth, bRot, bOct, bTune, bLevel,
        noiseLevel, noiseColor,
        cutoff, reso, morph, drive, keyTrack,
        bodyMix, bodyMaterial, bodyDecay, bodyBright,
        foldAmt, foldSym,
        e1a, e1d, e1s, e1r, e2a, e2d, e2s, e2r,
        lfo1Rate, lfo1Shape, lfo2Rate, lfo2Shape,
        chaosRate, chaosTurb,
        dlyTime, dlyFb, dlyMix, spread,
        glide, volume,
        aSwarm, mode,
        count
    };
    std::array<float, count> v {};
    std::array<float, numSources * numDests> matrix {};

    float operator[] (Index i) const noexcept { return v[(size_t) i]; }
};

class SynthEngine
{
public:
    static constexpr int numVoices    = 8;
    static constexpr int osFactorLog2 = 1;   // 2x oversampling for the voice section
    static constexpr int controlBlock = 32;  // samples (at the oversampled rate) between modulation updates

    explicit SynthEngine (juce::AudioProcessorValueTreeState&);

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>&, const juce::MidiBuffer&);
    int  getLatencySamples() const;

    // For the UI: per-voice activity, written on the audio thread.
    std::array<std::atomic<float>, numVoices> voiceLevels {};

private:
    struct Voice
    {
        int   note = -1;
        float velocity = 0.0f, randomValue = 0.0f;
        float pitch = 60.0f;      // glided pitch in semitones
        bool  gate = false, sustained = false;
        uint64_t age = 0;

        dsp::Adsr env1, env2;
        dsp::OrbitOsc oscA, oscB, swarmUp, swarmDown;
        std::array<dsp::Svf, 2> filter;
        std::array<dsp::ModalBody, 2> body;
        std::array<float, 2> noiseLp {};
        float gainSmoothed = 0.0f;

        bool isActive() const noexcept { return env1.isActive(); }
    };

    void readParameters (Snapshot& target) const;
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int note, float velocity);
    void startVoice (Voice&, int note, float velocity, float glideFrom);
    bool isMono() const noexcept { return target[Snapshot::mode] > 0.5f; }
    void noteOff (int note);
    void renderOversampled (float* left, float* right, int numSamples);
    void renderVoiceBlock (Voice&, float* left, float* right, int numSamples, const std::array<float, numSources>& globals);
    void processSpace (float* left, float* right, int numSamples);

    juce::AudioProcessorValueTreeState& state;
    std::array<std::atomic<float>*, Snapshot::count> rawParams {};
    std::array<std::atomic<float>*, numSources * numDests> rawMatrix {};

    Snapshot target, smooth;
    bool firstBlock = true;

    std::array<Voice, numVoices> voices;
    uint64_t voiceCounter = 0;
    bool  sustainPedal = false;
    std::array<int, 16> heldNotes {};   // mono-mode note stack
    int   numHeld = 0;
    float pitchBend = 0.0f, modWheel = 0.0f;

    dsp::Lfo lfo1, lfo2;
    dsp::Chaos chaos;
    dsp::Rng rng;
    std::array<dsp::DcBlocker, 2> dc;

    double hostRate = 44100.0, osRate = 88200.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    // SPACE — ping-pong delay at the host rate
    std::array<std::vector<float>, 2> delayLine;
    int   delayWrite = 0;
    float delaySamplesSmoothed = 0.0f;
    std::array<float, 2> delayDamp {};

    float volumeSmoothed = 0.0f;
};
} // namespace golum
