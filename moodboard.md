# Distortion Oppressor — Build Moodboard

## Platform and framework

Build a Windows x64 VST3 delay/distortion effect compatible with Ableton Live, using C++ and JUCE.

## Sound and processing

- Maximalist, overdriven, nearly chaotic distortion inspired by industrial machinery, furnaces, hammers, and screaming gears.
- Exactly **14 distinct audio-processing layers**, with no duplicate processing steps. Each layer must have an identifiable sonic purpose.
- If the proposed pipeline has fewer than 14 distinct layers, run a web search to discover additional distortion methods, algorithms, techniques, equations, or styles. Use the research to complete the 14-layer design without duplicating processing steps, and record sources for the selected techniques.
- Incorporate asymmetric saturation, wavefolding, intentional clipping, and filtered delay with distorted feedback. The complete selection and ordering of the 14 layers remains to be designed.
- Expose as many meaningful parameters within each layer as practical as individual knobs, maximizing control over each layer's impact on the final sound.
- Provide per-layer bypass and clearly grouped, expandable panels to accommodate detailed controls while preserving readability.

## Audio flow and layer arrangement

- Provide clear visual cues showing the direction and activity of audio flowing through the plugin and its layers. Indicators must reflect the current processing order.
- Allow users to reorder layers along the audio pipeline by dragging and dropping from a dedicated grip point on each layer. Reordering must change the actual audio-processing order, not just the visual layout.
- Give each grip a sharply contrasting texture so its purpose and location are obvious, including in Meltdown mode.
- Include a clearly indicated lock button that prevents layers from being moved while locked, without preventing adjustment of their audio parameters.

## Main controls

- Include a top-left **Attunement** window with a **128x128-pixel emote** that changes among exactly **32 discrete emotional states**, selected from the incoming MIDI's inferred tonal mode and melodic character. Show the estimated mode and wait when no notes arrive; do not cycle randomly or change the audio processing.

- Delay time, tempo sync, feedback, and dry/wet mix.
- **Furnace:** dense saturation and asymmetric folding that thickens with drive.
- **Hammer:** sharp, transient-driven folding for percussive impacts.
- **Gears:** interacting folding behavior and shifting thresholds for metallic overtones and grinding modulation, without duplicating processing layers.
- **Pressure:** overall intensity and instability, including distortion within delay feedback.

## Organics

- Include an **Organics** knob rendered as a fleshy organ.
- Give this knob its **own permanent fleshy palette, unaffected by Meltdown or any other visual modifications**. This is an explicit exception to global palette changes.
- Coordinate relevant parameters across all 14 layers while preserving individual adjustments.
- Progressively make the sound wetter, squelchier, and more biological: gurgles, slurps, throbs, and viscous movement, as though a meat-based organism had lived in a puddle of goo for 1,000 years.
- Minimum preserves the underlying industrial character; maximum makes the entire pipeline grotesquely organic.
- Use coordinated resonant filtering, formant shifts, nonlinear saturation, envelope-driven modulation, and unstable delay textures where appropriate, respecting the distinct-layer requirement.

## Meltdown

- Include a toggle labelled **Meltdown**, default off.
- When enabled, bypass all protective clipping, volume/output limiting, and feedback-energy caps, permitting extreme output and runaway feedback.
- Retain intentional distortion stages and numerical safeguards against NaN/infinity; these numerical safeguards must not impose an audible volume ceiling.
- Display a clear warning when engaged.
- Organics must preserve Meltdown's protection-bypass behavior.

## Visual identity

- Include a **Death** knob that adds bitcrushing and feedback through the existing crusher and delay layers, preserving the 14-layer count. A screaming skull window animates and melts into green sludge as Death increases. Its feedback remains protected unless Meltdown is enabled.

- Use conventional round knobs with clear pointers and randomly assigned rusty nail, gear, pipe, or glass-shard graphics centred inside them. The Organics knob retains its fleshy centre graphic and permanent independent palette.
- Display all numeric values with at most three decimal places. Keep on-screen labels concise; omit taglines, layer descriptions and decorative "A / B" copy.
- Keep Attunement in the top-left at 128x128 logical pixels, with fixed 8Hz analysis and display refresh.
- Use Gothic blackletter typography resembling **Cloister Black**, with a font licensed for redistribution and bundled for consistent Windows rendering.
- Use a readable companion font for small parameter values.
- Normal background: a muted, fire-like steel mill viewed through smoke-darkened glass, with subdued furnace glow, shadowy machinery, drifting smoke, and faint sparks. Keep controls and labels legible.
- Meltdown changes the entire interface palette, including backgrounds, controls, labels, meters, and visualizations, except the Organics knob:
  - Pure RGB red: **#FF0000**, RGB **(255, 0, 0)**.
  - Acid green: **#BEEF00**, RGB **(190, 239, 0)**.
  - Ash grey, dark grey, charcoal, and near-black tones inspired by a post-fire rubble pile and burned-out steel mill.
- Concentrate red and green in controls, meters, and furnace-like glows, with rubble tones supporting the background.
- Disabling Meltdown restores the normal palette. The Organics knob remains visually unchanged throughout.

## Engineering and validation

- Windows entry point: `powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\scripts\windows.ps1 -Action Build`. Use Ninja and the x64 C++ command-line toolchain; no Visual Studio IDE is required. Provide Test, Package and Install actions through the same script.

- Introduce every major code block with an explanatory comment describing its purpose and relevant sonic behavior.
- Use oversampling in distortion stages to manage aliasing and parameter smoothing to prevent unwanted clicks.
- With Meltdown off, provide controlled feedback and output protection.
- Validate DSP during development, then produce the Windows x64 `.vst3` and test it in Ableton Live on Windows.
- The Linux cloud environment can support development and DSP tests; the final Windows build and Ableton validation require a Windows toolchain and host.

## Starting state

At the time these requirements were recorded, the repository contained only a README and license. Plugin implementation had not begun.
