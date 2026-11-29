# Processing review

## Changes

- Take one parameter/transport snapshot per host block rather than rereading it
  for every internal chunk. Route transitions still update at a muted boundary.
- Feed Attunement inside the existing final-output loop, removing MIDI parsing
  and avoiding an extra pass over the audio.
- Prepare the constant delay-time smoothing coefficient once.
- Cache input/output gain conversions and crusher quantisation levels until
  their actual smoothed values change. Share crusher clock math between channels.
- Evaluate only the 32 nonzero Hilbert taps in their original accumulation order;
  replace per-tap modulo operations with a wrapped index.
- Precompute FFT windows, twiddles and bit reversal; reuse scratch space for both
  channels and cap FFT size at 4096. No playback allocations or locks are added.
- Fix a cancelled layer drag leaving the routing fade muted.

All fourteen distinct processors, oversampling, smoothing, parameter IDs,
Meltdown behavior and session routing remain.

## Measurements

Development-container measurements, GCC 14, C++17, `-O3 -DNDEBUG`.
Each DSP figure is the median of five runs over four seconds of 96kHz stereo.
The baseline uses the 0.1.1 core, compiled separately before editing its layout.

| DSP workload | Before | After | Time reduction |
| --- | ---: | ---: | ---: |
| Full chain | 269.299ms | 217.123ms | 19% |
| Furnace and delay only | 65.041ms | 60.321ms | 7% |
| Automated controls | 270.347ms | 218.850ms | 19% |

A second alternating run measured 269.934ms → 215.529ms for the full chain.
These are local workload measurements, not a platform-wide speed guarantee.

The before/after raw stereo captures were **bit-identical** for all three
workloads (9,216,000 bytes), with SHA-256:
`fa0f4a792aa74a1188d30ea5a4c338c10114c9cde8297a9311627c4b0c0528d8`.

Attunement is measured separately: four seconds of A440 stereo took 4.579ms
at 48kHz, 5.354ms at 96kHz and 6.717ms at 192kHz, including timing overhead.
FFT work is periodic; these averages do not imply a hard callback-time bound.
The benchmark also prints the longest measured 64-sample analysis block.

## Run

After the normal build, from the repository root:

```powershell
.\build\windows\oppressor_dsp_benchmark.exe
.\build\windows\oppressor_dsp_benchmark.exe --analysis
```

Or after the dependency-free core build on Linux:

```sh
./build-core/oppressor_dsp_benchmark
./build-core/oppressor_dsp_benchmark --analysis
```

Pass a file path instead of `--analysis` to save deterministic core output
for comparison. Compilation, input generation and capture writes are outside
the timed DSP section. Actual Live CPU/dropout testing remains a host check.
