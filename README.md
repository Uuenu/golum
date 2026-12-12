# GOLUM

**Orbital modular synthesis.** GOLUM is a polyphonic modular synthesizer. It builds as a **VST3**, an **AU** and a **Standalone** app on macOS, using JUCE 9. Windows and Linux builds should work but are untested.

![GOLUM](docs/ui.png)

## The rack

Row one is a **6-slot rack**, processed left to right:
- **ORBIT** and **NOISE** add into the running signal.
- Every other module transforms it.
- An ORBIT's **FM ←** input takes the ORBIT before it in the rack.

What you can do with a slot:
- **Change the module:** click the slot's header (or the **+** on an empty slot).
- **Reorder:** drag a header onto another slot to swap the two. The slot's controls and its patch-field pins move with it.
- **Empty it:** click **×**.

Each slot is a fixed set of parameters: a type plus 8 controls. Host automation and saved projects keep working whatever the rack looks like.

| Module | Idea |
|---|---|
| **ORBIT** | A point orbits the perimeter of an *n*-sided polygon, where *n* is continuous from 2.5 up to a circle. Its x/y projections go to L/R. A fractional *n* gives a shimmering, inharmonic edge. **Teeth** spikes the vertices and **Spin** rotates the shape. **Swarm** adds detuned unison. |
| **NOISE** | White noise with a tilt colour, decorrelated in stereo. |
| **FILTER** | Zero-delay-feedback SVF with LP→BP→HP morph, drive and key tracking. |
| **BODY** | A 6-mode physical resonator tuned to the note. **Matter** morphs it: string → wood → bar → bell. |
| **FOLD** | Sine wavefolder with symmetry. |
| **DRIVE** | Saturation with tone tilt, asymmetry and mix. |
| **COMB** | Comb resonator tuned to the note, with ± feedback and damping. |

The fixed row holds:
- the Amp and Mod envelopes
- 2 LFOs
- a **Lorenz-attractor CHAOS** source
- the ping-pong SPACE delay
- a MASTER section with glide, the **POLY/MONO** (legato) switch and volume

**PATCH FIELD** is an EMS-style pin matrix. Its 8 sources × 14 columns are two targets per rack slot (they follow whatever module is loaded there) plus global PITCH and LEVEL.
- Click to place a pin and drag to set its depth.
- Alt-click flips its sign.
- Double-click removes it.
- **RANDOM** rolls a musical patch and **CLEAR** empties the field.

## Presets

There are 20 presets:
- **FACTORY:** 8 general-purpose presets.
- **RAGE:** 12 presets for Carti-style type beats at ~150 BPM, including rage leads, 808 slides, bells, plucks and pads.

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
