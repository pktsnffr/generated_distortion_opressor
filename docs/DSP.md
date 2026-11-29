# The fourteen engines

This is an intentionally destructive serial processor, not a physical simulation
of a particular mill or organism. Each layer appears exactly once in the route.
Every layer has its own enabled flag, four detailed parameters and Blend. Global
macros modulate existing parameters in the engine without changing their saved
values or instantiating a second copy of a layer.

## Distinct methods

1. **Furnace:** `tanh(drive * x + bias) - tanh(bias)`, with different negative
   drive and envelope-controlled supply sag. The zero-point subtraction avoids
   making a constant output from silence.
2. **Hammer:** fast and slow envelopes isolate impacts; a transient-weighted
   signal undergoes signed power-law shaping `sign(x) * abs(x)^contour`.
3. **Razor Fold:** periodic triangle folding
   `1 - 4*abs(frac(x/4 + 1/4) - 1/2)`, with offset compensation, asymmetry and
   threshold. Unlike saturation, peaks turn back on themselves repeatedly.
4. **Diode Wound:** interpolate half-wave and full-wave rectification, with
   a dead zone, polarity and leakage, followed by its own DC blocker.
5. **Screaming Gears:** multiply input by a mix of one sinusoidal carrier and
   two multiplied inharmonic carriers; their ratio determines metallic sidebands.
6. **Rubble:** jittered clock accumulation controls sample/hold; held values are
   rounded to `2^(bits-1)` levels with optional quantisation dither. There is no
   amplitude ceiling: the quantisation grid extends beyond full scale.
7. **Corrosion:** integrate `clamp(x - last, -fall/sr, rise/sr)` with memory
   and a modulated corrosion rate. This limits derivatives, not absolute level.
8. **Iron Memory:** integrate a coercive equilibrium
   `tanh(field*x + remanence*m - coercion*direction)` into magnetisation `m`.
   This is an artistic hysteresis model, not a calibrated Jiles–Atherton model.
9. **Pressure Valve:** topology-preserving state-variable filter with envelope
   and Organics cutoff modulation; continuously morph low/band/high-pass output.
10. **Meat Throat:** a parallel bank of three band-pass resonances interpolates
    vowel formants; throat scale, Q and gurgle control the moving cavities.
11. **Shrapnel:** four first-order all-pass sections use
    `y = a*x + z; z = x - a*y`, with spread and motion. It changes phase
    dispersion rather than applying another amplitude distortion.
12. **Spectral Shear:** a 63-tap Hamming-windowed Hilbert FIR and matched
    31-sample direct delay form a quadrature pair; complex rotation shifts
    frequencies additively, unlike the symmetric sidebands of ring modulation.
13. **Bone Polynomial:** weighted zero-centred Chebyshev terms T2, T3 and T5
    add even and odd harmonics with independently controlled excitation.
14. **Goo Reservoir:** interpolated fractional delay, ping-pong cross-feedback,
    one-pole feedback damping and slow organic read-head drift. The delay is a
    distinct time-domain reservoir, not another copy of the dispersive layer.

## Macro interaction and containment

Organics changes sag, impact recovery/contour, folding offset/threshold, diode
leakage, gear detuning, crusher clock/depth, slew viscosity, magnetic inertia,
valve resonance, vowel motion, phase motion, spectral flutter, harmonic
excitation and delay damping/drift. Individual controls remain the base values.
Furnace, Hammer and Gears bias their respective processors; Pressure adds drive,
folding/harmonic excitation and feedback. Death changes the existing crusher's
bit depth/clock and reservoir's feedback. Bypassing those layers bypasses their
Death contributions.

Containment caps feedback gain to 0.94, bounds recirculated samples and limits
the final output to ±0.98. Meltdown disables all three protections. Intentional
bounded transfer functions still sound like the chosen effects. User gain trims
remain controls, not automatic energy limits. NaN/infinity repair is unconditional
and clears poisoned local history; it does not clamp large finite signals.

## Runtime design and limitations

- JUCE oversamples the complete chain 2× with a polyphase IIR filter and integer
  latency compensation. It reduces, but cannot eliminate, aliasing from extreme
  folding, hard edges or intentional crushing.
- Continuous settings ramp over roughly 12ms; read-head time follows over 80ms.
  Coefficients update every 32 oversampled samples. Layer bypass ramps instead
  of hard switching. The wrapper fades out/in over 4ms around route changes.
- A single atomic 56-bit word holds the permutation. XML state persists that
  word plus all host parameters; malformed permutations are ignored.
- Render allocates no buffers or locks. Playback setup allocates two 2.5-second
  delay buffers. Sample rates from 44.1 to 192kHz are exercised by core tests;
  the host wrapper also tests 44.1/48/96kHz mono and stereo.
- Attunement observes final host-rate output in the existing write loop, with no
  MIDI dependency. Its prepared FFT runs at 8Hz; see [analysis](ATTUNEMENT.md)
  and [processing measurements](PERFORMANCE.md).
- Reservoir sync supports divisions from 1/32 through one bar, clamped to 2.4s
  at slow tempos. Missing/invalid BPM falls back to 120. Time modulation
  deliberately creates pitch bends.
- Finite precision eventually overflows under runaway feedback. Only that
  invalid arithmetic is repaired. Meltdown has no guaranteed tail decay; the
  reported 120-second host tail is a practical finite host hint, not a cap.
- Random knob materials are cosmetic, chosen per editor instance. Audio jitter
  uses a deterministic local generator for reproducible offline renders.

## Design references

These are reference descriptions of the underlying methods, not claims that
their source code was incorporated. Fourteen distinct methods are specified, so
the brief's conditional search for missing layers was not needed.

- Julius O. Smith, [Waveshaping](https://ccrma.stanford.edu/~jos/pasp/Waveshaping.html),
  [Allpass filters](https://ccrma.stanford.edu/~jos/pasp/Allpass_Filters.html), and
  [Delay interpolation](https://ccrma.stanford.edu/~jos/pasp/Delay_Line_Interpolation.html).
- Vadim Zavalishin, [The Art of VA Filter Design](https://www.native-instruments.com/fileadmin/ni_media/downloads/pdf/VAFilterDesign_2.1.0.pdf),
  for topology-preserving state-variable filtering.
- Julius O. Smith, [Hilbert transform](https://ccrma.stanford.edu/~jos/sasp/Hilbert_Transform.html),
  for analytic/quadrature signal principles.
- JUCE [Oversampling](https://docs.juce.com/master/classdsp_1_1Oversampling.html)
  and [VST3 plugin support](https://github.com/juce-framework/JUCE).
