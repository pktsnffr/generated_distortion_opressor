# Distortion Oppressor

Current version: **0.2.0**. Check the VST3 version when replacing an older build.

## Windows x64

Install Git, CMake 3.24+, Ninja, and Microsoft C++ Build Tools (x64 compiler,
Windows SDK and CMake tools). The Visual Studio IDE is not required.

```powershell
git clone https://github.com/pktsnffr/generated_distortion_opressor.git
cd generated_distortion_opressor
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\windows.ps1 -Action Build
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\windows.ps1 -Action Test
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\windows.ps1 -Action Package
```

Install from an Administrator PowerShell after closing Live:

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\windows.ps1 -Action Install
```

Or choose a writable custom folder:

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\windows.ps1 -Action Install -Destination "$env:USERPROFILE\VST3"
```

The script uses Ninja and activates the x64 compiler automatically. Outputs:

- Plugin: `build\windows\DistortionOppressor_artefacts\Release\VST3\Distortion Oppressor.vst3`
- Standalone: `build\windows\DistortionOppressor_artefacts\Release\Standalone\Distortion Oppressor.exe`
- Package: `dist\Distortion-Oppressor-Windows-x64.zip`

Install copies the whole bundle to `C:\Program Files\Common Files\VST3`.
Enable Live's VST3 system folder (or your custom folder), then rescan.
Optional arguments: `-Jobs 4`, `-BuildDirectory build/windows`, `-Configuration Release`.
Use `-Action Configure` to configure without compiling.

## Controls

Fourteen reorderable distortion/delay layers, 79 knobs and 97 host parameters.
Unlock, then drag a striped grip to reorder. Each layer has bypass, blend and
four detailed controls. Double-click resets a knob; Shift-drag adjusts finely.
Click a value to type. Values display at most three decimal places.

- **Organics:** wet, squelchy modulation across the pipeline; its fleshy palette stays fixed.
- **Death:** bitcrushing and feedback, with a skull melting into green sludge.
- **Meltdown:** removes output and feedback protection. Extreme levels are possible.
- **Attunement:** top-left 128×128 emote with 32 states, following the final stereo output's average tone at 8 Hz.

Attunement works automatically from audio. Its Hz readout is a rolling spectral
average after mix, gain and output protection; no MIDI routing is needed.
[Analysis and state map](docs/ATTUNEMENT.md).

![Normal interface](assets/normal.png)

![Meltdown interface](assets/meltdown.png)

## Development

JUCE 8.0.6 is fetched with a pinned SHA-256. The chain uses 2× oversampling,
smoothed parameters, preallocated audio buffers, and saved layer ordering.
Existing parameter IDs and fourteen-layer sessions are retained.

DSP and output-audio analysis tests without GUI dependencies:

```sh
cmake -S . -B build-core -DOPPRESSOR_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core --parallel 4
ctest --test-dir build-core --output-on-failure
```

For a Linux plugin build, install ALSA, X11, FreeType, Fontconfig and OpenGL
development packages, then:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
xvfb-run -a ctest --test-dir build --output-on-failure
```

Windows CI runs the same PowerShell commands, tests repeatable packaging and
installation, validates the VST3 with pluginval, and captures the interface.
Actual Ableton Live testing is still required.

[Performance measurements and benchmark commands](docs/PERFORMANCE.md).

[DSP](docs/DSP.md) · [Validation](docs/VALIDATION.md) · [Licences](THIRD_PARTY_NOTICES.md)
