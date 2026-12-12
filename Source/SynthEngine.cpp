#include "SynthEngine.h"

namespace golum
{
using namespace juce;

namespace
{
    float midiToHz (float semis) noexcept { return 440.0f * std::exp2 ((semis - 69.0f) / 12.0f); }
}

void SynthEngine::SlotState::resetState (int slotIndex)
{
    osc.reset (0.13 * slotIndex);
    swarmUp.reset (0.37 + 0.11 * slotIndex);
    swarmDown.reset (0.71 + 0.07 * slotIndex);
    for (auto& f : filter) f.reset();
    for (auto& b : body) b.reset();
    noiseLp = {}; toneLp = {}; combDamp = {};
    for (auto& c : comb) std::fill (c.begin(), c.end(), 0.0f);
    combWrite = 0;
}

SynthEngine::SynthEngine (AudioProcessorValueTreeState& apvts) : state (apvts)
{
    const char* ids[Snapshot::count] = {
        id::ENV1_A, id::ENV1_D, id::ENV1_S, id::ENV1_R, id::ENV2_A, id::ENV2_D, id::ENV2_S, id::ENV2_R,
        id::LFO1_RATE, id::LFO1_SHAPE, id::LFO2_RATE, id::LFO2_SHAPE,
        id::CHAOS_RATE, id::CHAOS_TURB,
        id::DLY_TIME, id::DLY_FB, id::DLY_MIX, id::SPREAD,
        id::GLIDE, id::VOLUME, id::MODE
    };
    for (int i = 0; i < Snapshot::count; ++i)
    {
        rawParams[(size_t) i] = state.getRawParameterValue (ids[i]);
        jassert (rawParams[(size_t) i] != nullptr);
    }
    for (int slot = 0; slot < numSlots; ++slot)
    {
        rawSlotType[(size_t) slot] = state.getRawParameterValue (slotTypeId (slot));
        for (int k = 0; k < paramsPerSlot; ++k)
            rawSlotParams[(size_t) slot][(size_t) k] = state.getRawParameterValue (slotParamId (slot, k));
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

    const size_t combSize = (size_t) (osRate / 16.0) + 8;     // down to ~16 Hz
    for (auto& v : voices)
        for (auto& s : v.slots)
            for (auto& c : s.comb)
                c.assign (combSize, 0.0f);

    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices)
    {
        v.env1.kill(); v.env2.kill();
        for (int i = 0; i < numSlots; ++i) v.slots[(size_t) i].resetState (i);
        v.note = -1; v.gate = false; v.sustained = false;
    }
    numHeld = 0;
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
    for (size_t s = 0; s < (size_t) numSlots; ++s)
    {
        t.slotType[s] = jlimit (0, numSlotTypes - 1, (int) std::round (rawSlotType[s]->load (std::memory_order_relaxed)));
        for (size_t k = 0; k < (size_t) paramsPerSlot; ++k)
            t.slotNorm[s][k] = rawSlotParams[s][k]->load (std::memory_order_relaxed);
    }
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
        for (int i = 0; i < numSlots; ++i)
            v.slots[(size_t) i].resetState (i);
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

        // Smooth continuous parameters; discrete ones (and slots that just changed type) jump.
        const float k = 1.0f - std::exp (-dt / 0.015f);
        for (size_t i = 0; i < (size_t) Snapshot::count; ++i)
            smooth.v[i] += (target.v[i] - smooth.v[i]) * k;
        for (auto i : { Snapshot::lfo1Shape, Snapshot::lfo2Shape, Snapshot::mode })
            smooth.v[(size_t) i] = target.v[(size_t) i];
        for (size_t s = 0; s < (size_t) numSlots; ++s)
        {
            const bool changed = smooth.slotType[s] != target.slotType[s];
            smooth.slotType[s] = target.slotType[s];
            const auto& spec = typeSpec (smooth.slotType[s]);
            for (size_t p = 0; p < (size_t) paramsPerSlot; ++p)
            {
                auto& value = smooth.slotNorm[s][p];
                const bool stepped = p < (size_t) spec.numParams && spec.params[p].step > 0.0f;
                value = (changed || stepped) ? target.slotNorm[s][p] : value + (target.slotNorm[s][p] - value) * k;
                if (p < (size_t) spec.numParams)
                    slotReal[s][p] = normToReal (spec.params[p], value);
            }
        }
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
            {
                configureVoice (v, dt, globals);
                renderVoiceBlock (v, left + start, right + start, n);
            }
            voiceLevels[vi].store (v.isActive() ? v.env1.value : 0.0f, std::memory_order_relaxed);
        }
    }

    for (int i = 0; i < numSamples; ++i)
    {
        left[i]  = dc[0].tick (left[i]);
        right[i] = dc[1].tick (right[i]);
    }
}

void SynthEngine::configureVoice (Voice& v, float dt, const std::array<float, numSources>& globals)
{
    using S = Snapshot;
    const float fs = (float) osRate;

    // ── Patch field ──────────────────────────────────────────────────────────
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
        const float* row = smooth.matrix.data() + s * numDests;
        for (int d = 0; d < numDests; ++d)
            mod[(size_t) d] += value * row[d];
    }

    // ── Pitch & glide ────────────────────────────────────────────────────────
    const float glide = smooth[S::glide];
    if (glide > 0.001f)
        v.pitch += ((float) v.note - v.pitch) * (1.0f - std::exp (-dt / (glide * 0.35f)));
    else
        v.pitch = (float) v.note;
    const float basePitch = v.pitch + pitchBend;
    const float pitchMod  = 24.0f * mod[dstPitch];

    // ── Slots ────────────────────────────────────────────────────────────────
    for (int si = 0; si < numSlots; ++si)
    {
        auto& st = v.slots[(size_t) si];
        const int type = smooth.slotType[(size_t) si];
        if (type != st.type) { st.resetState (si); st.type = type; }

        const auto& spec = typeSpec (type);
        std::array<float, paramsPerSlot> p = slotReal[(size_t) si];
        for (int t = 0; t < 2; ++t)                       // apply this slot's two patch targets
            if (spec.targetParam[(size_t) t] >= 0)
            {
                const auto& ps = spec.params[(size_t) spec.targetParam[(size_t) t]];
                const float amount = mod[(size_t) slotDest (si, t)] * spec.targetScale[(size_t) t];
                auto& value = p[(size_t) spec.targetParam[(size_t) t]];
                if (ps.fmt == Fmt::hz) value *= std::exp2 (amount);   // cutoff: octaves
                else                   value = dsp::clamp (value + amount, ps.min, ps.max);
            }

        switch ((SlotType) type)
        {
            case SlotType::orbit:
            {
                const float pitch = basePitch + 12.0f * p[4] + p[5] + pitchMod;
                st.inc   = (double) std::min (midiToHz (pitch), fs * 0.45f) / (double) fs;
                st.sides = dsp::clamp (p[0], 2.5f, 12.0f);
                st.teeth = p[1];
                const float spinHz = (p[2] >= 0.0f ? 1.0f : -1.0f) * p[2] * p[2] * 12.0f;
                st.spinPhase += (double) (spinHz * dt);
                st.spinPhase -= std::floor (st.spinPhase);
                const float rot = dsp::twoPi * (float) st.spinPhase;
                st.rc = std::cos (rot); st.rs = std::sin (rot);
                st.fmDepth = p[3] * p[3] * 4.0f;
                st.level   = p[6];
                st.swarm   = p[7] > 0.001f;
                const float cents = 4.0f + 42.0f * p[7] * p[7];
                st.upRatio   = std::exp2 ((double) cents / 1200.0);
                st.downRatio = 1.0 / st.upRatio;
                st.swarmSide = st.swarm ? std::min (1.0f, p[7] * 3.0f) : 0.0f;
                st.swarmNorm = 1.0f / (1.0f + 0.9f * st.swarmSide);
                break;
            }
            case SlotType::noise:
                st.level = p[0] * 0.7f;
                st.color = p[1];
                break;
            case SlotType::filter:
            {
                const float cutoff = p[0] * std::exp2 (p[4] * (basePitch - 60.0f) / 12.0f);
                st.filter[0].set (cutoff, fs, p[1]);
                auto& a = st.filter[0]; auto& b = st.filter[1];
                b.k = a.k; b.a1 = a.a1; b.a2 = a.a2; b.a3 = a.a3;
                st.morph = p[2] * 2.0f;
                st.drive = 1.0f + p[3] * 6.0f;
                st.driveComp = 1.0f / (1.0f + p[3] * 1.5f);
                st.bpGain = std::max (1.0f, a.k);
                break;
            }
            case SlotType::body:
                st.mix = p[0];
                if (st.mix > 0.0005f)
                {
                    st.body[0].configure (midiToHz (basePitch), fs, p[1], p[2], p[3]);
                    for (size_t m = 0; m < (size_t) dsp::ModalBody::numModes; ++m)
                    {
                        auto& a = st.body[0].modes[m]; auto& b = st.body[1].modes[m];
                        b.k = a.k; b.a1 = a.a1; b.a2 = a.a2; b.a3 = a.a3;
                    }
                    st.body[1].gains = st.body[0].gains;
                    st.body[1].live  = st.body[0].live;
                }
                break;
            case SlotType::fold:
                st.foldGain = 1.0f + p[0] * 7.0f;
                st.foldWet  = std::min (1.0f, p[0] * 4.0f);
                st.foldBias = p[1] * dsp::pi * 0.5f;
                break;
            case SlotType::drive:
                st.drvGain   = 1.0f + 29.0f * p[0] * p[0];
                st.drvBias   = p[2] * 0.6f;
                st.drvOffset = std::tanh (st.drvGain * st.drvBias);
                st.tone      = p[1];
                st.toneCoef  = 1.0f - std::exp (-dsp::twoPi * 1800.0f / fs);
                st.drvMix    = p[3];
                break;
            case SlotType::comb:
            {
                const float f = midiToHz (basePitch + p[0]);
                const float maxDelay = (float) st.comb[0].size() - 4.0f;
                st.combDelay    = dsp::clamp (fs / std::max (1.0f, f), 2.0f, maxDelay);
                st.combFb       = p[1] * 0.985f;
                st.combDampCoef = 1.0f - 0.92f * p[2];
                st.combNorm     = 1.0f - 0.85f * std::abs (st.combFb);
                st.mix          = p[3];
                break;
            }
            case SlotType::empty:
            case SlotType::count:
                break;
        }
    }

    v.env1.set (smooth[S::e1a], smooth[S::e1d], smooth[S::e1s], smooth[S::e1r], fs);
    v.env2.set (smooth[S::e2a], smooth[S::e2d], smooth[S::e2s], smooth[S::e2r], fs);
    v.gainTarget = 0.32f * dsp::clamp (1.0f + mod[dstLevel], 0.0f, 2.0f);   // LEVEL destination
}

void SynthEngine::renderVoiceBlock (Voice& v, float* left, float* right, int n)
{
    const float spread   = smooth[Snapshot::spread];
    const float gainStep = (v.gainTarget - v.gainSmoothed) / (float) n;

    for (int i = 0; i < n; ++i)
    {
        float sig[2] = { 0.0f, 0.0f };
        float prevOrbit = 0.0f;

        for (int si = 0; si < numSlots; ++si)
        {
            auto& st = v.slots[(size_t) si];
            switch ((SlotType) st.type)
            {
                case SlotType::orbit:
                {
                    const double inc = st.inc * (1.0 + (double) (st.fmDepth * prevOrbit));
                    float x, y;
                    st.osc.tick (inc, st.sides, st.teeth, st.rc, st.rs, x, y);
                    float l = x, r = dsp::lerp (x, y, spread);
                    if (st.swarm)
                    {
                        float ux, uy, dx, dy;
                        st.swarmUp.tick   (inc * st.upRatio,   st.sides, st.teeth, st.rc, st.rs, ux, uy);
                        st.swarmDown.tick (inc * st.downRatio, st.sides, st.teeth, st.rc, st.rs, dx, dy);
                        const float mid = 0.5f * (ux + dx);
                        l = st.swarmNorm * (l + st.swarmSide * dsp::lerp (mid, ux, spread));
                        r = st.swarmNorm * (r + st.swarmSide * dsp::lerp (mid, dy, spread));
                    }
                    sig[0] += st.level * l;
                    sig[1] += st.level * r;
                    prevOrbit = x;
                    break;
                }
                case SlotType::noise:
                {
                    if (st.level <= 0.0f) break;
                    const float wl = rng.nextBipolar();
                    const float w[2] = { wl, dsp::lerp (wl, rng.nextBipolar(), spread) };
                    for (int c = 0; c < 2; ++c)
                    {
                        auto& lp = st.noiseLp[(size_t) c];
                        lp += (w[c] - lp) * 0.06f;
                        const float shaped = st.color < 0.0f ? dsp::lerp (w[c], lp * 3.0f, -st.color) : dsp::lerp (w[c], w[c] - lp, st.color);
                        sig[c] += st.level * shaped;
                    }
                    break;
                }
                case SlotType::filter:
                    for (int c = 0; c < 2; ++c)
                    {
                        float lp, bp, hp;
                        st.filter[(size_t) c].tick (dsp::fastTanh (sig[c] * st.drive) * st.driveComp, lp, bp, hp);
                        bp *= st.bpGain;
                        sig[c] = st.morph < 1.0f ? dsp::lerp (lp, bp, st.morph) : dsp::lerp (bp, hp, st.morph - 1.0f);
                    }
                    break;
                case SlotType::body:
                    if (st.mix > 0.0005f)
                        for (int c = 0; c < 2; ++c)
                            sig[c] = dsp::lerp (sig[c], st.body[(size_t) c].tick (sig[c]), st.mix);
                    break;
                case SlotType::fold:
                    if (st.foldWet > 0.0f)
                        for (int c = 0; c < 2; ++c)
                            sig[c] = dsp::lerp (sig[c], std::sin (sig[c] * st.foldGain * dsp::pi * 0.5f + st.foldBias), st.foldWet);
                    break;
                case SlotType::drive:
                    for (int c = 0; c < 2; ++c)
                    {
                        float y = (dsp::fastTanh (st.drvGain * (sig[c] + st.drvBias)) - st.drvOffset) / (1.0f + 0.15f * std::sqrt (st.drvGain));
                        auto& lp = st.toneLp[(size_t) c];
                        lp += (y - lp) * st.toneCoef;
                        y = st.tone < 0.0f ? dsp::lerp (y, lp, -st.tone) : dsp::lerp (y, y + (y - lp), st.tone);
                        sig[c] = dsp::lerp (sig[c], y, st.drvMix);
                    }
                    break;
                case SlotType::comb:
                {
                    const int size = (int) st.comb[0].size();
                    float pos = (float) st.combWrite - st.combDelay;
                    if (pos < 0.0f) pos += (float) size;
                    const int i0 = (int) pos;
                    const int i1 = i0 + 1 < size ? i0 + 1 : 0;
                    const float frac = pos - (float) i0;
                    for (int c = 0; c < 2; ++c)
                    {
                        auto& line = st.comb[(size_t) c];
                        const float d = line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * frac;
                        auto& damp = st.combDamp[(size_t) c];
                        damp += (d - damp) * st.combDampCoef;
                        const float w = sig[c] + st.combFb * damp;
                        line[(size_t) st.combWrite] = dsp::fastTanh (w);
                        sig[c] = dsp::lerp (sig[c], w * st.combNorm, st.mix);
                    }
                    st.combWrite = st.combWrite + 1 < size ? st.combWrite + 1 : 0;
                    break;
                }
                case SlotType::empty:
                case SlotType::count:
                    break;
            }
        }

        const float env = v.env1.tick();
        v.env2.tick();
        v.gainSmoothed += gainStep;
        const float gain = env * v.gainSmoothed;
        left[i]  += sig[0] * gain;
        right[i] += sig[1] * gain;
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
