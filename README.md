# GOLUM

**Orbital modular synthesis.** GOLUM is a polyphonic modular synthesizer. It builds as a **VST3**, an **AU** and a **Standalone** app on macOS, using JUCE 9. Windows and Linux builds should work but are untested.

![GOLUM](docs/ui.png)

## What makes it sound different

| Module | Idea |
|---|---|
| **01/02 ORBIT A/B** | A point orbits the perimeter of an *n*-sided polygon, where *n* is continuous from 2.5 up to a circle. Its x/y projections are two waveforms 90° apart, sent to L/R. A fractional *n* breaks the cycle and gives a shimmering, inharmonic edge. **Teeth** pushes vertices into star spikes. **Rotate** turns the shape. B can FM A (through-zero). |
| **03 NOISE** | White noise with a tilt colour, decorrelated across the stereo field. |
| **04 FILTER** | Zero-delay-feedback SVF with continuous LP→BP→HP morph, drive and key tracking. |
| **05 BODY** | A 6-mode physical resonator tuned to each note. **Matter** morphs the mode ratios: string → wood → free bar → bell. |
| **06 FOLD** | Sine wavefolder with symmetry. |
| **07–13** | Amp/Mod envelopes, 2 LFOs, a **Lorenz-attractor CHAOS** source, ping-pong SPACE delay, glide, volume. |
| **14 ORBIT VIEW** | Live XY trace of the output over the ideal polygon. |
| **15 PATCH FIELD** | An EMS-style pin matrix: 8 sources × 12 destinations. Each pin is an automatable parameter. Click to place a pin, drag for depth, Alt-click to flip polarity, double-click to remove. |

The voice section runs at 2× oversampling. It has 8 voices, and supports sustain pedal, pitch bend (±2 st) and the mod wheel (as a matrix source). There are 8 factory presets.

## Build

```sh
git clone --recursive <repo> && cd golum      # or: git submodule update --init
brew install cmake ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The build output goes to `build/Golum_artefacts/Release/{VST3,AU,Standalone}`. By default the plug-ins are copied into `~/Library/Audio/Plug-Ins`. Turn this off with `-DGOLUM_COPY_PLUGIN=OFF`.

### Dev tool

`build/GolumRender_artefacts/Release/GolumRender <dir>` does three things:
- renders every preset to WAV
- prints peak/RMS levels and checks for NaN/Inf
- snapshots the UI to `ui.png`
