# Validation record and Windows host checklist

## Automated coverage

`ctest --test-dir build -C Release --output-on-failure` runs three real suites:

- **DSP:** each of the 14 algorithms transforms audio; bypass recovers input;
  route order affects sound; Organics/Death change output; block partitioning
  is deterministic; tempo sync produces the expected echo onset; containment
  decays while Meltdown permits feedback above full scale; NaN/infinity are
  repaired; defaults stay silent on silent input; range endpoints and live
  modulation exercise 44.1/48/96/192kHz core rates.
- **Plugin integration:** all 97 parameters exist; routing locks and recalls;
  parameters recall from binary XML state; malformed state is ignored; mono
  and stereo run at 44.1/48/96kHz; oversampling latency is reported; 4097-sample
  host blocks work despite a 128-sample preparation limit; route changes and
  factory reset work. A cancelled reorder must recover full output. Attunement
  is compared with an independent analyser fed the actual final output; MIDI
  cannot activate or alter it, and output attenuation makes the display idle.
- **Audio Attunement:** known tones and mixtures, noise, opposite-polarity and
  one-sided stereo, DC, very large and non-finite samples, silence, frequency
  movement, block independence and allocation-free FFT processing are verified.
  Cadence tests require exactly eight ticks per second across 44.1/48/96/192kHz
  with one-sample, irregular and multi-second blocks, including zero-block checks.

`oppressor_plugin_tests --render <absolute-directory>` additionally constructs
the actual editor, captures normal/Meltdown palettes to PNG, and resizes to the
minimum editor size. Linux rendering uses Xvfb; Windows uses the runner desktop.
The render test also compares every pixel of the Organics control between themes.
It verifies Attunement's top-left 128x128 bounds and captures an atlas whose
32 portraits are checked pairwise for unique artwork, excluding their labels.
The display timer is checked at 125ms. All 79 dials and host parameter text are
checked for a maximum of three decimal places without quantising parameter values.

During development in the Linux cloud environment, the Release DSP suite, full
Linux VST3/standalone build, plugin integration suite, and both editor renders
were executed successfully. The MinGW cross-build was investigated but JUCE 8
explicitly rejects that compiler; the supported Windows toolchain is MSVC.
The native Windows GitHub Actions job builds and tests the target platform.
Check its actual run result rather than treating the workflow file as proof.

The Linux VST3 also passed **pluginval 1.0.4, strictness level 5**, random seed
`0x713357`, including editor creation during processing, automation, state,
audio across 44.1/48/96kHz and 64–1024-sample blocks, and bus checks. The separate
Steinberg validator was not supplied to pluginval and its optional test was
skipped. The core passed AddressSanitizer and UndefinedBehaviorSanitizer tests.
Windows CI repeats pluginval on the actual Windows VST3.

## Ableton Live on Windows — manual acceptance required

These checks require the actual host and have **not** been performed in the
Linux cloud environment. Automated tests alone do not certify Live compatibility.

1. Run `powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\windows.ps1 -Action Build`, install the full VST3 bundle and
   rescan in a current Windows version of Ableton Live. Verify the plugin is
   discovered under audio effects and opens without errors.
2. At low monitor level, feed a drum loop, a sustained synth and a vocal. Sweep
   the four detailed controls and Blend on every layer; verify bypass and each
   macro, especially Organics and Death, are audible and responsive.
3. Compare HOST SYNC echo spacing with Live's metronome. Change tempo while
   playing; check deliberate pitch glide rather than discontinuities. Exercise
   several device buffer sizes and 44.1/48/96kHz sessions.
4. Unlock layers and drag **only the striped grip** across and between rows;
   drag near viewport edges to scroll. Verify route order changes the sound,
   the flow display follows, and locking prevents moves without blocking knobs.
5. Automate parameters, save a Live set with a reordered route, close/reopen it,
   and verify values/order. Duplicate instances; verify their state is separate.
6. Confirm normal/Meltdown palette transitions, fixed Organics colours, round
   knobs with centred relic graphics, expanding panels, minimum window size, and the skull's animated
   scream, drips and rising green sludge under Death.
7. Use external attenuation and a separate limiter for monitoring. Test that
   Meltdown permits finite peaks beyond full scale and unbounded feedback gain;
   then disengage it and verify output containment. The external monitor limiter
   is not part of this plugin. Avoid testing unsafe levels on unprotected speakers.
8. Run offline export and compare real-time behavior. Check CPU/dropouts with
   multiple instances; test transport stop/start, bypass, removal and reopening.
9. Feed audio without MIDI and verify Attunement's tone/emote follows the output.
   Change distortion, wet mix and output gain; check the display reacts to the
   audible result, including delay tails. Silence should show Awaiting audio.
   Reopen the editor during playback and confirm the current analysis appears.

Record Windows/Live versions, audio device, sample rate, buffer size and results
when completing this checklist.
