#include "SynthEngine.h"

namespace golum
{
using namespace juce;

namespace
{
    float midiToHz (float semis) noexcept { return 440.0f * std::exp2 ((semis - 69.0f) / 12.0f); }
}

SynthEngine::SynthEngine (AudioProcessorValueTreeState& apvts) : state (apvts)
{
    const char* ids[Snapshot::count] = {
        id::A_SIDES, id::A_TEETH, id::A_ROT, id::A_OCT, id::A_TUNE, id::A_FM, id::A_LEVEL,
        id::B_SIDES, id::B_TEETH, id::B_ROT, id::B_OCT, id::B_TUNE, id::B_LEVEL,
        id::NOISE_LEVEL, id::NOISE_COLOR,
        id::FLT_CUTOFF, id::FLT_RESO, id::FLT_MORPH, id::FLT_DRIVE, id::FLT_KEY,
        id::BODY_MIX, id::BODY_MATERIAL, id::BODY_DECAY, id::BODY_BRIGHT,
        id::FOLD_AMT, id::FOLD_SYM,
        id::ENV1_A, id::ENV1_D, id::ENV1_S, id::ENV1_R, id::ENV2_A, id::ENV2_D, id::ENV2_S, id::ENV2_R,
        id::LFO1_RATE, id::LFO1_SHAPE, id::LFO2_RATE, id::LFO2_SHAPE,
        id::CHAOS_RATE, id::CHAOS_TURB,
        id::DLY_TIME, id::DLY_FB, id::DLY_MIX, id::SPREAD,
        id::GLIDE, id::VOLUME,
        id::A_SWARM, id::MODE
    };
    for (int i = 0; i < Snapshot::count; ++i)
    {
        rawParams[(size_t) i] = state.getRawParameterValue (ids[i]);
        jassert (rawParams[(size_t) i] != nullptr);
    }
    for (int s = 0; s < numSources; ++s)
        for (int d = 0; d < numDests; ++d)
            rawMatrix[(size_t) (s * numDests + d)] = state.getRawParameterValue (matrixId (s, d));

    for (auto& l : voiceLevels) l.store (0.0f);
    lfo2.rng.state = 0x1234567u;
}

void SynthEngine::prepare (double sampleRate, int maxBlockSize)
{
    hostRate = sampleRate;
    osRate   = sampleRate * (1 << osFactorLog2);

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (2, osFactorLog2,
                      juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing ((size_t) maxBlockSize);

    for (auto& line : delayLine)
        line.assign ((size_t) (sampleRate * 2.0) + 4, 0.0f);

    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices)
    {
        v.env1.kill(); v.env2.kill();
        for (auto& f : v.filter) f.reset();
        for (auto& b : v.body) b.reset();
        v.note = -1; v.gate = false; v.sustained = false;
    }
    for (auto& d : dc) d.reset();
    for (auto& line : delayLine) std::fill (line.begin(), line.end(), 0.0f);
    delayDamp = {};
    delayWrite = 0;
    firstBlock = true;
    if (oversampler) oversampler->reset();
}

int SynthEngine::getLatencySamples() const
{
    return oversampler ? (int) std::round (oversampler->getLatencyInSamples()) : 0;
}

void SynthEngine::readParameters (Snapshot& t) const
{
    for (size_t i = 0; i < (size_t) Snapshot::count; ++i)
        t.v[i] = rawParams[i]->load (std::memory_order_relaxed);
    for (size_t i = 0; i < t.matrix.size(); ++i)
        t.matrix[i] = rawMatrix[i]->load (std::memory_order_relaxed);
}

// ── MIDI ─────────────────────────────────────────────────────────────────────
void SynthEngine::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOn())
        noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        pitchBend = ((float) m.getPitchWheelValue() - 8192.0f) / 8192.0f * 2.0f;
    else if (m.isControllerOfType (1))
        modWheel = (float) m.getControllerValue() / 127.0f;
    else if (m.isSustainPedalOn())
        sustainPedal = true;
    else if (m.isSustainPedalOff())
    {
        sustainPedal = false;
        for (auto& v : voices)
            if (v.sustained) { v.sustained = false; v.gate = false; v.env1.noteOff(); v.env2.noteOff(); }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        for (auto& v : voices) { v.gate = false; v.sustained = false; v.env1.noteOff(); v.env2.noteOff(); }
}

void SynthEngine::noteOn (int note, float velocity)
{
    // Pitch the new voice glides from: the most recently started voice.
    float glideFrom = (float) note;
    uint64_t newest = 0;
    for (auto& v : voices)
        if (v.isActive() && v.age >= newest) { newest = v.age; glideFrom = v.pitch; }

    if (isMono())
    {
        // note stack, newest last
        for (int i = 0; i < numHeld; ++i)
            if (heldNotes[(size_t) i] == note) { std::copy (heldNotes.begin() + i + 1, heldNotes.begin() + numHeld, heldNotes.begin() + i); --numHeld; break; }
        if (numHeld == (int) heldNotes.size()) { std::copy (heldNotes.begin() + 1, heldNotes.end(), heldNotes.begin()); --numHeld; }
        heldNotes[(size_t) numHeld++] = note;

        auto& v = voices[0];
        for (size_t i = 1; i < voices.size(); ++i)
            if (voices[i].gate) { voices[i].gate = false; voices[i].env1.noteOff(); voices[i].env2.noteOff(); }

        if (v.gate && v.isActive())          // legato: glide, keep envelopes running
        {
            v.note = note;
            v.sustained = false;
            if (smooth[Snapshot::glide] <= 0.001f) v.pitch = (float) note;
            return;
        }
        startVoice (v, note, velocity, v.isActive() ? v.pitch : glideFrom);
        return;
    }

    Voice* chosen = nullptr;
    for (auto& v : voices)                                   // retrigger the same note
        if (v.isActive() && v.note == note) { chosen = &v; break; }
    if (chosen == nullptr)
        for (auto& v : voices)                               // a free voice
            if (! v.isActive()) { chosen = &v; break; }
    if (chosen == nullptr)                                   // steal: released first, then oldest
    {
        uint64_t best = std::numeric_limits<uint64_t>::max();
        for (auto& v : voices)
        {
            const uint64_t score = v.age + (v.gate ? (uint64_t) 1 << 40 : 0);
            if (score < best) { best = score; chosen = &v; }
        }
    }

    startVoice (*chosen, note, velocity, glideFrom);
}

void SynthEngine::startVoice (Voice& v, int note, float velocity, float glideFrom)
{
    const bool wasActive = v.isActive();
    v.note = note;
    v.velocity = velocity;
    v.randomValue = rng.nextBipolar();
    v.gate = true;
    v.sustained = false;
    v.age = ++voiceCounter;
    v.pitch = smooth[Snapshot::glide] > 0.001f ? glideFrom : (float) note;
    if (! wasActive)
    {
        v.oscA.reset (0.0);
        v.oscB.reset (0.25);
        v.swarmUp.reset (0.37);
        v.swarmDown.reset (0.71);
        for (auto& f : v.filter) f.reset();
        for (auto& b : v.body) b.reset();
        v.gainSmoothed = 0.0f;
    }
    v.env1.noteOn();
    v.env2.noteOn();
}

void SynthEngine::noteOff (int note)
{
    if (isMono() && numHeld > 0)
    {
        for (int i = 0; i < numHeld; ++i)
            if (heldNotes[(size_t) i] == note) { std::copy (heldNotes.begin() + i + 1, heldNotes.begin() + numHeld, heldNotes.begin() + i); --numHeld; break; }
        auto& v = voices[0];
        if (v.gate && v.note == note && numHeld > 0)
        {
            v.note = heldNotes[(size_t) numHeld - 1];         // fall back to the previous held note
            if (smooth[Snapshot::glide] <= 0.001f) v.pitch = (float) v.note;
            return;
        }
    }

    for (auto& v : voices)
        if (v.note == note && v.gate)
        {
            if (sustainPedal) { v.sustained = true; continue; }
            v.gate = false;
            v.env1.noteOff();
            v.env2.noteOff();
        }
}

// ── Rendering ────────────────────────────────────────────────────────────────
void SynthEngine::process (AudioBuffer<float>& buffer, const MidiBuffer& midi)
{
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    readParameters (target);
    if (firstBlock) { smooth = target; volumeSmoothed = Decibels::decibelsToGain (target[Snapshot::volume]); firstBlock = false; }

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), 2, (size_t) numSamples);
    auto up = oversampler->processSamplesUp (block);
    up.clear();
    float* upL = up.getChannelPointer (0);
    float* upR = up.getChannelPointer (1);
    const int factor = 1 << osFactorLog2;

    int cursor = 0;
    for (const auto meta : midi)
    {
        const int pos = jlimit (0, numSamples, meta.samplePosition);
        if (pos > cursor)
        {
            renderOversampled (upL + cursor * factor, upR + cursor * factor, (pos - cursor) * factor);
            cursor = pos;
        }
        handleMidi (meta.getMessage());
    }
    if (cursor < numSamples)
        renderOversampled (upL + cursor * factor, upR + cursor * factor, (numSamples - cursor) * factor);

    oversampler->processSamplesDown (block);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    processSpace (L, R, numSamples);

    const float volTarget = Decibels::decibelsToGain (target[Snapshot::volume], -47.9f);
    for (int i = 0; i < numSamples; ++i)
    {
        volumeSmoothed += (volTarget - volumeSmoothed) * 0.002f;
        L[i] = dsp::fastTanh (L[i] * volumeSmoothed);
        R[i] = dsp::fastTanh (R[i] * volumeSmoothed);
    }

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

void SynthEngine::renderOversampled (float* left, float* right, int numSamples)
{
    for (int start = 0; start < numSamples; start += controlBlock)
    {
        const int n = std::min (controlBlock, numSamples - start);
        const float dt = (float) n / (float) osRate;

        // Smooth parameters toward their targets (discrete ones jump).
        const float k = 1.0f - std::exp (-dt / 0.015f);
        for (size_t i = 0; i < (size_t) Snapshot::count; ++i)
            smooth.v[i] += (target.v[i] - smooth.v[i]) * k;
        smooth.v[Snapshot::aOct] = target.v[Snapshot::aOct];
        smooth.v[Snapshot::bOct] = target.v[Snapshot::bOct];
        smooth.v[Snapshot::lfo1Shape] = target.v[Snapshot::lfo1Shape];
        smooth.v[Snapshot::lfo2Shape] = target.v[Snapshot::lfo2Shape];
        smooth.v[Snapshot::mode] = target.v[Snapshot::mode];
        for (size_t i = 0; i < smooth.matrix.size(); ++i)
            smooth.matrix[i] += (target.matrix[i] - smooth.matrix[i]) * k;

        std::array<float, numSources> globals {};
        globals[srcLfo1]  = lfo1.advance (smooth[Snapshot::lfo1Rate], dt, (int) smooth[Snapshot::lfo1Shape]);
        globals[srcLfo2]  = lfo2.advance (smooth[Snapshot::lfo2Rate], dt, (int) smooth[Snapshot::lfo2Shape]);
        globals[srcChaos] = chaos.advance (smooth[Snapshot::chaosRate], smooth[Snapshot::chaosTurb], dt);
        globals[srcWheel] = modWheel;

        for (size_t vi = 0; vi < voices.size(); ++vi)
        {
            auto& v = voices[vi];
            if (v.isActive())
                renderVoiceBlock (v, left + start, right + start, n, globals);
            voiceLevels[vi].store (v.isActive() ? v.env1.value : 0.0f, std::memory_order_relaxed);
        }
    }

    for (int i = 0; i < numSamples; ++i)
    {
        left[i]  = dc[0].tick (left[i]);
        right[i] = dc[1].tick (right[i]);
    }
}

void SynthEngine::renderVoiceBlock (Voice& v, float* left, float* right, int n, const std::array<float, numSources>& globals)
{
    using S = Snapshot;
    const auto& p = smooth;
    const float fs = (float) osRate;
    const float dt = (float) n / fs;

    // ── Modulation sources & matrix ──────────────────────────────────────────
    std::array<float, numSources> src = globals;
    src[srcEnv2] = v.env2.value;
    src[srcVelo] = v.velocity;
    src[srcKey]  = dsp::clamp (((float) v.note - 60.0f) / 24.0f, -1.0f, 1.0f);
    src[srcRand] = v.randomValue;

    std::array<float, numDests> mod {};
    for (int s = 0; s < numSources; ++s)
    {
        const float value = src[(size_t) s];
        if (value == 0.0f) continue;
        const float* row = p.matrix.data() + s * numDests;
        for (int d = 0; d < numDests; ++d)
            mod[(size_t) d] += value * row[d];
    }

    // ── Pitch & glide ────────────────────────────────────────────────────────
    const float glide = p[S::glide];
    if (glide > 0.001f)
        v.pitch += ((float) v.note - v.pitch) * (1.0f - std::exp (-dt / (glide * 0.35f)));
    else
        v.pitch = (float) v.note;

    const float basePitch = v.pitch + pitchBend;
    const float pitchA = basePitch + 12.0f * p[S::aOct] + p[S::aTune] + 24.0f * mod[dstAPitch];
    const float pitchB = basePitch + 12.0f * p[S::bOct] + p[S::bTune] + 24.0f * mod[dstBPitch];
    const double incA  = (double) std::min (midiToHz (pitchA), fs * 0.45f) / (double) fs;
    const double incB  = (double) std::min (midiToHz (pitchB), fs * 0.45f) / (double) fs;

    const float sidesA = dsp::clamp (p[S::aSides] + 6.0f * mod[dstASides], 2.5f, 12.0f);
    const float sidesB = dsp::clamp (p[S::bSides] + 6.0f * mod[dstBSides], 2.5f, 12.0f);
    const float rotA   = dsp::twoPi * (p[S::aRot] + mod[dstARot]);
    const float rotB   = dsp::twoPi * p[S::bRot];
    const float rcA = std::cos (rotA), rsA = std::sin (rotA);
    const float rcB = std::cos (rotB), rsB = std::sin (rotB);
    const float fm  = dsp::clamp (p[S::aFm] + mod[dstFm], 0.0f, 1.0f);
    const float fmDepth = fm * fm * 4.0f;

    const float swarm      = p[S::aSwarm];
    const bool  swarmOn    = swarm > 0.001f;
    const float swarmCents = 4.0f + 42.0f * swarm * swarm;
    const double swarmUpRatio   = std::exp2 ((double) swarmCents / 1200.0);
    const double swarmDownRatio = 1.0 / swarmUpRatio;
    const float swarmSide  = swarmOn ? std::min (1.0f, swarm * 3.0f) : 0.0f;
    const float swarmNorm  = 1.0f / (1.0f + 0.9f * swarmSide);

    const float levelA = p[S::aLevel], levelB = p[S::bLevel], noise = p[S::noiseLevel] * 0.7f;
    const float color  = p[S::noiseColor];
    const float spread = p[S::spread];

    // ── Filter ───────────────────────────────────────────────────────────────
    const float keyOct = p[S::keyTrack] * (basePitch - 60.0f) / 12.0f;
    const float cutoff = p[S::cutoff] * std::exp2 (keyOct + 6.0f * mod[dstCutoff]);
    const float reso   = dsp::clamp (p[S::reso] + mod[dstReso], 0.0f, 1.0f);
    v.filter[0].set (cutoff, fs, reso);
    v.filter[1].k = v.filter[0].k; v.filter[1].a1 = v.filter[0].a1; v.filter[1].a2 = v.filter[0].a2; v.filter[1].a3 = v.filter[0].a3;
    const float morph = p[S::morph] * 2.0f;
    const float drive = 1.0f + p[S::drive] * 6.0f;
    const float driveComp = 1.0f / (1.0f + p[S::drive] * 1.5f);
    const float bpGain = std::max (1.0f, v.filter[0].k);

    // ── Body ─────────────────────────────────────────────────────────────────
    const float bodyMix = dsp::clamp (p[S::bodyMix] + mod[dstBody], 0.0f, 1.0f);
    if (bodyMix > 0.0005f)
    {
        const float material = dsp::clamp (p[S::bodyMaterial] + mod[dstMaterial], 0.0f, 1.0f);
        v.body[0].configure (midiToHz (basePitch), fs, material, p[S::bodyDecay], p[S::bodyBright]);
        for (size_t m = 0; m < (size_t) dsp::ModalBody::numModes; ++m)
        {
            auto& a = v.body[0].modes[m];
            auto& b = v.body[1].modes[m];
            b.k = a.k; b.a1 = a.a1; b.a2 = a.a2; b.a3 = a.a3;
        }
        v.body[1].gains = v.body[0].gains;
        v.body[1].live  = v.body[0].live;
    }

    // ── Fold ─────────────────────────────────────────────────────────────────
    const float fold     = dsp::clamp (p[S::foldAmt] + mod[dstFold], 0.0f, 1.0f);
    const float foldGain = 1.0f + fold * 7.0f;
    const float foldWet  = std::min (1.0f, fold * 4.0f);
    const float foldBias = p[S::foldSym] * dsp::pi * 0.5f;

    // ── Envelopes & level ────────────────────────────────────────────────────
    v.env1.set (p[S::e1a], p[S::e1d], p[S::e1s], p[S::e1r], fs);
    v.env2.set (p[S::e2a], p[S::e2d], p[S::e2s], p[S::e2r], fs);
    const float gainTarget = 0.32f * dsp::clamp (1.0f + mod[dstLevel], 0.0f, 2.0f);
    const float gainStep   = (gainTarget - v.gainSmoothed) / (float) n;

    for (int i = 0; i < n; ++i)
    {
        float bx, by, ax, ay;
        v.oscB.tick (incB, sidesB, p[S::bTeeth], rcB, rsB, bx, by);
        v.oscA.tick (incA * (1.0 + (double) (fmDepth * bx)), sidesA, p[S::aTeeth], rcA, rsA, ax, ay);

        float in[2];
        float aL = ax, aR = dsp::lerp (ax, ay, spread);
        if (swarmOn)
        {
            const double fmInc = incA * (1.0 + (double) (fmDepth * bx));
            float ux, uy, dx, dy;
            v.swarmUp.tick   (fmInc * swarmUpRatio,   sidesA, p[S::aTeeth], rcA, rsA, ux, uy);
            v.swarmDown.tick (fmInc * swarmDownRatio, sidesA, p[S::aTeeth], rcA, rsA, dx, dy);
            const float mid = 0.5f * (ux + dx);
            aL = swarmNorm * (aL + swarmSide * dsp::lerp (mid, ux, spread));
            aR = swarmNorm * (aR + swarmSide * dsp::lerp (mid, dy, spread));
        }
        in[0] = levelA * aL + levelB * bx;
        in[1] = levelA * aR + levelB * dsp::lerp (bx, by, spread);

        if (noise > 0.0f)
        {
            const float wl = rng.nextBipolar();
            const float wr = dsp::lerp (wl, rng.nextBipolar(), spread);
            const float w[2] = { wl, wr };
            for (int c = 0; c < 2; ++c)
            {
                v.noiseLp[(size_t) c] += (w[c] - v.noiseLp[(size_t) c]) * 0.06f;
                const float lp = v.noiseLp[(size_t) c];
                const float shaped = color < 0.0f ? dsp::lerp (w[c], lp * 3.0f, -color) : dsp::lerp (w[c], w[c] - lp, color);
                in[c] += noise * shaped;
            }
        }

        const float env  = v.env1.tick();
        v.env2.tick();
        v.gainSmoothed += gainStep;
        const float gain = env * v.gainSmoothed;

        for (int c = 0; c < 2; ++c)
        {
            float lp, bp, hp;
            v.filter[(size_t) c].tick (dsp::fastTanh (in[c] * drive) * driveComp, lp, bp, hp);
            bp *= bpGain;
            float x = morph < 1.0f ? dsp::lerp (lp, bp, morph) : dsp::lerp (bp, hp, morph - 1.0f);

            if (bodyMix > 0.0005f)
                x = dsp::lerp (x, v.body[(size_t) c].tick (x), bodyMix);

            if (foldWet > 0.0f)
                x = dsp::lerp (x, std::sin (x * foldGain * dsp::pi * 0.5f + foldBias), foldWet);

            (c == 0 ? left : right)[i] += x * gain;
        }
    }

    if (! v.env1.isActive())
    {
        v.note = -1;
        v.gate = false;
        v.env2.kill();
    }
}

void SynthEngine::processSpace (float* L, float* R, int numSamples)
{
    const float mix = smooth[Snapshot::dlyMix];
    const float fb  = target[Snapshot::dlyFb];
    const int size  = (int) delayLine[0].size();
    const float targetDelay = jlimit (4.0f, (float) size - 4.0f, target[Snapshot::dlyTime] * (float) hostRate);
    if (delaySamplesSmoothed <= 0.0f) delaySamplesSmoothed = targetDelay;
    const float damp = 1.0f - std::exp (-dsp::twoPi * 4500.0f / (float) hostRate);

    auto read = [&] (const std::vector<float>& line, float delay)
    {
        float pos = (float) delayWrite - delay;
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos;
        const int i1 = (i0 + 1) % size;
        const float f = pos - (float) i0;
        return line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * f;
    };

    for (int i = 0; i < numSamples; ++i)
    {
        delaySamplesSmoothed += (targetDelay - delaySamplesSmoothed) * 0.0004f;
        const float dl = read (delayLine[0], delaySamplesSmoothed);
        const float dr = read (delayLine[1], delaySamplesSmoothed);

        delayDamp[0] += (dl - delayDamp[0]) * damp;
        delayDamp[1] += (dr - delayDamp[1]) * damp;

        delayLine[0][(size_t) delayWrite] = 0.5f * (L[i] + R[i]) + fb * dsp::fastTanh (delayDamp[1]);
        delayLine[1][(size_t) delayWrite] = fb * dsp::fastTanh (delayDamp[0]);
        delayWrite = (delayWrite + 1) % size;

        L[i] += mix * dl;
        R[i] += mix * dr;
    }
}
} // namespace golum
