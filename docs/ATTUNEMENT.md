# Attunement: 32 faces in the furnace glass

The top-left monitor is a fixed **128×128 logical-pixel canvas**. It displays
exactly 32 discrete emotional states driven by incoming MIDI, not by a random
timer. Higher-DPI hosts may scale those logical pixels. Each state has a distinct
pixel portrait and name, with modal ornaments and contour-driven eyes/mouth.
The monitor follows the normal/Meltdown palette; Organics remains independent.

## Feed the monitor in Ableton Live

1. Put Distortion Oppressor on an audio track carrying the sound to process.
2. Create a MIDI track. Show Live's In/Out routing controls.
3. In the MIDI track's **MIDI To** selectors, choose the audio track containing
   the effect, then choose **Distortion Oppressor** as the device destination.
4. Play a MIDI clip, or select a MIDI input and use the appropriate monitoring /
   arm settings for live playing. The emote should leave **Awaiting MIDI**.

This uses the VST3 event input. Existing installations may need Live to rescan
the updated plugin before the device appears as a MIDI destination. The audio
effect still needs an audio source; it is not a synthesizer. It consumes MIDI
for analysis, emits no MIDI, and does not change audio in response to notes.
Actual Live routing must be checked in the Windows host; automated plugin tests
verify event reception, not Live's particular routing UI.

## Emotional map

| Estimated family | Held / ritual | Flowing / melodic | Angular / leaping | Fractured / dense |
| --- | --- | --- | --- | --- |
| Ionian (major) | Content | Joyful | Exhilarated | Ecstatic |
| Dorian | Resolute | Curious | Defiant | Feral |
| Phrygian | Wary | Ominous | Wrathful | Possessed |
| Lydian | Dreaming | Wonderstruck | Weightless | Transcendent |
| Mixolydian | Wry | Playful | Swaggering | Reckless |
| Aeolian (natural minor) | Pensive | Mournful | Desolate | Grieving |
| Locrian | Uneasy | Paranoid | Dreadful | Terrified |
| Chromatic / poor modal fit | Numb | Conflicted | Fractured | Unhinged |

![All 32 actual emotes: modal families across columns, melodic behaviours down rows](../assets/attunement-32.png)

## What it measures

- A rolling history of up to 64 note onsets / eight seconds contributes
  velocity-weighted, gradually decaying pitch-class evidence. Currently held
  notes also contribute, with channel-aware releases and sustain-pedal handling.
- Seven diatonic modes are evaluated at all twelve candidate tonics. Scale
  coverage, tonic repetition, phrase onset and bass evidence guide the estimate.
  Dense chromatic material or poor scale fit selects the eighth family.
- Onsets within 35ms form a chord group. The top-note path between groups,
  repetition, step/leap balance and chord density determine the melodic category.
  A chromatic scalar line can be flowing; a diatonic chord cluster can be fractured.
- Analysis runs at fixed 125ms sample-clock boundaries (8 Hz), including inside
  large blocks. The emote display has its own 125ms refresh timer. Two agreeing estimates
  stabilize state changes; the first active estimate can appear immediately.
- The display waits two seconds after the last release/pedal event when nothing
  is held. Sustained notes remain active. A new phrase after the idle interval
  clears old note history. Host playback preparation/release clears the analyser.
- Shared pitch collections make relative modes and tonic inference ambiguous.
  Short fragments provide less evidence. The displayed `~` percentage is a
  heuristic fit score, not a calibrated probability or an objective emotion
  measurement. Non-diatonic scales are approximated by the best available family.

## Implementation and checks

Analysis uses fixed arrays, sample-offset event timing and one packed atomic
reading for the editor. It runs with the editor closed, allocates no buffers in
the audio callback, and ignores large SysEx without copying it. It introduces
no processing layer, host parameter, audio modulation or audio latency.

`midi_attunement` tests known modal/contour phrases reaching all 32 states,
transposition, rolling history, idle expiry, channel separation, repeated note
lifetimes, sustain and All Sound Off. Plugin integration tests feed real MIDI
buffers and verify bit-identical audio against an instance without MIDI.
The render test checks top-left placement and 128×128 size at both editor sizes,
and compares the portrait pixels of every pair of states to ensure uniqueness.
