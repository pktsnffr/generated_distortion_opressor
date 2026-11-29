# Distortion Oppressor

## Clone, build, test and install — Windows x64

Prerequisites: Windows 10/11 x64, Git, CMake 3.22+, and **Visual Studio 2022 with
Desktop development with C++ and the Windows SDK**. Run steps 1–3 in PowerShell.
The first configure downloads pinned JUCE 8.0.6; no separate VST SDK is required.

1. **Clone.**

   ```powershell
   git clone https://github.com/pktsnffr/generated_distortion_opressor.git
   cd generated_distortion_opressor
   ```

2. **Configure and build 64-bit Release binaries.**

   ```powershell
   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Release --parallel 4
   ```

3. **Test and optionally stage the complete VST3 bundle.**

   ```powershell
   ctest --test-dir build -C Release --output-on-failure
   cmake --install build --config Release --component plugin --prefix dist
   ```

   Plugin: `build\DistortionOppressor_artefacts\Release\VST3\Distortion Oppressor.vst3`
   (a directory; copy the **whole bundle**, not just its inner module).
   Standalone: `build\DistortionOppressor_artefacts\Release\Standalone\Distortion Oppressor.exe`.

4. **Install.** Close Live, open PowerShell **as Administrator**, change to this
   repository directory, and run:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\install-windows.ps1
   ```

   This copies the bundle into `C:\Program Files\Common Files\VST3`.
   For a writable custom VST3 folder instead:

   ```powershell
   .\scripts\install-windows.ps1 -Destination "$env:USERPROFILE\VST3"
   ```

5. **Load in Ableton Live.** Enable **Preferences → Plug-Ins → VST3 system
   folders**, then Rescan. For a custom installation, enable the VST3 custom
   folder and select the destination above. Insert **pktsnffr → Distortion
   Oppressor** on an audio track. Start with low monitoring volume.

## Fourteen engines. One industrial-organic catastrophe.

A delay/distortion machine with the temperament of a steel mill coming apart.
Furnaces breathe, gears scream, transients strike iron, and the echoes decay into
something that should never have learned to live. Expect deliberately ugly,
dissonant, abrasive sound. Its 14 distinct serial layers expose **70 layer
knobs**, 14 bypasses, nine global knobs, tempo controls, Meltdown and a routing
lock: **97 automatable host parameters** in total.

| Position | Layer | Distinct process / four controls, plus Blend |
| --- | --- | --- |
| 01 | Furnace | Asymmetric biased tanh: Heat, Bias, Asymmetry, Sag |
| 02 | Hammer | Transient-selective power contour: Impact, Attack, Recovery, Contour |
| 03 | Razor Fold | Triangular wavefolding: Folds, Threshold, Offset, Skew |
| 04 | Diode Wound | Full/half-wave rectification: Full wave, Dead zone, Polarity, Leak |
| 05 | Screaming Gears | Inharmonic ring modulation: Speed, Ratio, Mesh, Wobble |
| 06 | Rubble | Quantisation + sample/hold: Bits, Clock, Dither, Jitter |
| 07 | Corrosion | Asymmetric slew distortion: Rise, Fall, Memory, Grain |
| 08 | Iron Memory | Magnetic hysteresis model: Field, Coercion, Remanence, Inertia |
| 09 | Pressure Valve | Envelope-following resonant SVF: Cutoff, Resonance, Follow, Mode |
| 10 | Meat Throat | Three vocal formants: Vowel, Throat, Resonance, Gurgle |
| 11 | Shrapnel | All-pass phase dispersion: Frequency, Spread, Motion, Rate |
| 12 | Spectral Shear | Hilbert frequency shifting: Shift, Sideband, Flutter, Rate |
| 13 | Bone Polynomial | Chebyshev harmonics: Second, Third, Fifth, Excitation |
| 14 | Goo Reservoir | Fractional stereo feedback delay: Time, Feedback, Damping, Drift |

The all-pass cascade and formant bank are internal parts of their respective
algorithms, not extra layers. See [DSP notes](docs/DSP.md) for equations and
references; [moodboard](moodboard.md) is the creative brief.

## Play the machinery

- **Furnace / Hammer / Gears / Pressure:** macros bias existing engines without
  adding duplicate steps. Input/Output trim gain; Wet blends the chain and input.
- **Organics:** the fleshy organ has its own permanent palette. Turn it toward
  a 1,000-year-old meat organism living in goo: resonant squelches, shifting
  throats, gurgles and viscous echoes. It coordinates all 14 layers without
  overwriting their individual settings.
- **Death:** reduces Rubble's bit depth and sample clock while increasing
  Reservoir feedback. The skull monitor screams, drips and melts into rising
  green sludge. These are the existing crusher and delay, so their bypasses
  still work.
- **Reorder:** click **LAYERS LOCKED** to unlock. Drag a card's contrasting
  hatched grip onto another card. The route and actual DSP order change;
  a short fade masks the switch. Relock to prevent movement while retaining
  parameter control. Meters and travelling dots show audio direction/activity.
- **Edit:** Shift-drag for precision, double-click to restore a knob's default,
  or click its value to type. FOLD/OPEN collapses a panel without bypassing audio.
  Scroll to reach all 14 layers.
- **Tempo:** HOST SYNC uses Live's BPM and the selected division for Reservoir;
  otherwise its Time knob sets milliseconds. Missing host tempo falls back to
  120 BPM. Delay time is bounded to 2.4 seconds.
- **Recall:** sessions save all parameters and the layer permutation.
  RESET MILL restores factory settings, locked routing and Meltdown off.

## Attunement — the mill listens to MIDI

The top-left **128×128-pixel Attunement** window reacts to incoming MIDI with
**32 distinct emotional emotes**: eight estimated tonal families × four melodic
behaviours (held, flowing, angular, fractured). Its iron-mask expression and
emotion label change with the music; the display shows the estimated mode and
a heuristic confidence score. With no notes it reads **Awaiting MIDI**.

To feed it in Live, keep Distortion Oppressor on an audio track, create a MIDI
track, and set that MIDI track's **MIDI To** destination to the audio track and
then **Distortion Oppressor** in the device destination selector. Play a MIDI
clip or monitor an armed MIDI input. Enable Live's In/Out routing view if needed.
Receiving audio alone does not provide MIDI note information. The effect accepts
notes for analysis but generates no sound from MIDI and sends no MIDI output;
the distortion pipeline and its 97 parameters remain unchanged.

See [the 32-state map and analysis details](docs/ATTUNEMENT.md).

## Meltdown

**Meltdown defaults OFF. It removes protective output clipping and feedback-energy
caps, allowing extreme levels and runaway feedback.** Lower monitoring volume
before enabling it. DAW limiters and hardware gain remain outside this plugin.

With containment active, feedback gain is capped at 0.94, feedback samples are
bounded, and output is limited to ±0.98. Meltdown removes these protections;
intentional saturation, wavefolding, quantisation and other selected effects
remain. Input/output gain knobs remain user trims. Only non-finite arithmetic is
repaired in both modes: finite audio has no protective ceiling in Meltdown.
No finite-precision processor can sustain mathematically infinite energy.

The control room shifts to **#FF0000 red**, **#BEEF00 acid green**, ash, charcoal
and post-fire rubble greys. **Organics and its value display retain their fleshy
colours.** Normal mode restores smoky steel and furnace glow. Rusty nail, gear,
pipe and glass-shard knobs are randomly assigned when the editor opens.
The bundled blackletter font is UnifrakturCook; numeric text remains readable.
All scenery is procedural.

Actual editor captures (Death at 88%):

![Normal smoky steel-mill interface with blackletter labels and relic knobs](assets/normal.png)

![Meltdown red and acid-green interface with the Organics flesh palette preserved](assets/meltdown.png)

## Development and validation

The chain runs at **2× sample rate** using JUCE polyphase IIR oversampling with
reported host latency. Mono/stereo are supported. Parameters are smoothed,
storage is preallocated, oversized host blocks are chunked, and routing uses an
atomic permutation. Layer moves are saved as non-parameter state.

Offline DSP tests need only CMake and a C++17 compiler:

```sh
cmake -S . -B build-core -DOPPRESSOR_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core --parallel 4
ctest --test-dir build-core --output-on-failure
```

For full Linux development on Debian/Ubuntu:

```sh
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build libasound2-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev xvfb
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
xvfb-run -a ctest --test-dir build --output-on-failure
```

Supply `-DJUCE_SOURCE_DIR=/path/to/JUCE` to reuse a pinned local checkout.
The `Build and test` GitHub Actions workflow builds Windows x64 VST3/standalone,
runs both suites, and uploads a staged plugin and interface captures. This does
not establish Ableton compatibility until the Windows host checks in
[VALIDATION.md](docs/VALIDATION.md) are completed.

Original code: MIT. JUCE and the font have separate licences; read
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) before distributing binaries.
