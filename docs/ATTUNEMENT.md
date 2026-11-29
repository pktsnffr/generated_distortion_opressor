# Attunement

The top-left 128×128 emote follows the **final stereo output audio** at 8 Hz.
No MIDI routing is needed. Silence shows **Awaiting audio**. The Hz readout is
a rolling **spectral average**, not a fundamental-frequency tuner.

## Analysis

- A read-only tap observes the samples sent to the host after dry/wet mix,
  output gain, route fade and output protection.
- A prepared 2048–4096-point Hann-window FFT runs every 125ms. The size is capped
  to bound periodic work. Left/right powers are added, so opposite-polarity or
  one-sided stereo does not disappear through mono cancellation.
- DC is removed for analysis. The power-weighted spectral centroid between
  40Hz and 20kHz (below Nyquist) is averaged over recent frames for the Hz value.
- Smoothed pitch-class evidence estimates seven modal families; noisy or poorly
  fitting spectra select Chromatic. Recent dominant-pitch movement distinguishes
  held, flowing and angular material; broadband noise selects fractured.
- Two agreeing classifications stabilize changes. The display also refreshes
  at 8 Hz. Averaging and the analysis window make this a recent-tone display,
  not a sample-instantaneous meter.
- Output below approximately -100dBFS RMS becomes idle. After half a second of
  silence, tonal history is cleared. Delay tails remain visible while audible.
- High finite Meltdown levels are normalized **only inside the analyser** before
  the FFT. This adds no audio limiter and never changes the output samples.

## States

| Family | Held | Flowing | Angular | Fractured |
| --- | --- | --- | --- | --- |
| Ionian | Content | Joyful | Exhilarated | Ecstatic |
| Dorian | Resolute | Curious | Defiant | Feral |
| Phrygian | Wary | Ominous | Wrathful | Possessed |
| Lydian | Dreaming | Wonderstruck | Weightless | Transcendent |
| Mixolydian | Wry | Playful | Swaggering | Reckless |
| Aeolian | Pensive | Mournful | Desolate | Grieving |
| Locrian | Uneasy | Paranoid | Dreadful | Terrified |
| Chromatic | Numb | Conflicted | Fractured | Unhinged |

![32 emotes](../assets/attunement-32.png)

Distortion, harmonics, chords and shared scales make modal inference ambiguous.
The labels are visual interpretations of audio features, not objective emotion
measurements or guaranteed musical-key detection.

## Verification

Tests cover known frequencies and equal-power mixtures, spectral changes,
noise, stereo cancellation, one-sided audio, DC, non-finite and very large
samples, silence, melodic movement, block partitioning, exact 8Hz cadence and
no allocations during analysis. Wrapper tests independently analyse its final
output and require the same reading, prove MIDI cannot drive the display, and
verify input audio attenuated below the output threshold remains idle.
