#pragma once
#include <array>
#include <algorithm>
#include <cmath>

namespace oppressor
{
constexpr int layerCount = 14, controlsPerLayer = 5;
constexpr double pi = 3.14159265358979323846;

// One shared catalogue defines host parameters, DSP defaults, labels, and help text.
struct ControlSpec
{
    const char* name;
    float low, high, initial;
    const char* unit;
    bool logarithmic = false;
    float from01(float v) const noexcept
    {
        v = std::clamp(v, 0.0f, 1.0f);
        return logarithmic ? low * std::pow(high / low, v) : low + v * (high - low);
    }
    float to01(float v) const noexcept
    {
        return std::clamp(logarithmic ? std::log(std::max(low, v) / low) / std::log(high / low)
                                    : (v - low) / (high - low), 0.0f, 1.0f);
    }
};
struct LayerSpec
{
    const char *id, *name, *description;
    std::array<ControlSpec, controlsPerLayer> controls;
};
inline constexpr ControlSpec blend { "Blend", 0, 100, 45, "%" };
inline constexpr std::array<LayerSpec, layerCount> layers {{
    { "furnace", "Furnace", "Biased, asymmetric hyperbolic saturation; molten iron under pressure.", {{
        {"Heat", 1, 24, 2.8f, "x", true}, {"Bias", -0.8f, 0.8f, 0.12f, ""},
        {"Asymmetry", 0, 100, 35, "%"}, {"Sag", 0, 100, 25, "%"}, blend }} },
    { "hammer", "Hammer", "Transient-selective impact shaping; the strike and recovery of a forge hammer.", {{
        {"Impact", 0, 12, 3, "x"}, {"Attack", 0.1f, 30, 2, "ms", true},
        {"Recovery", 10, 500, 100, "ms", true}, {"Contour", 0.35f, 2, 0.8f, ""}, blend }} },
    { "fold", "Razor Fold", "Periodic triangular wavefolding; signal peaks turn back into serrated edges.", {{
        {"Folds", 1, 14, 2.4f, "x"}, {"Threshold", 0.1f, 1, 0.65f, ""},
        {"Offset", -1, 1, 0.08f, ""}, {"Skew", 0, 100, 30, "%"}, blend }} },
    { "rectify", "Diode Wound", "Variable full/half-wave rectification; torn waveform polarity and DC removal.", {{
        {"Full wave", 0, 100, 65, "%"}, {"Dead zone", 0, 0.7f, 0.04f, ""},
        {"Polarity", -1, 1, 1, ""}, {"Leak", 0, 100, 20, "%"}, blend }} },
    { "gears", "Screaming Gears", "Inharmonic ring modulation; interlocking steel teeth create sidebands.", {{
        {"Speed", 5, 2400, 73, "Hz", true}, {"Ratio", 0.1f, 7, 1.414f, ""},
        {"Mesh", 0, 100, 45, "%"}, {"Wobble", 0, 100, 15, "%"}, blend }} },
    { "crusher", "Rubble", "Quantisation and sample/hold decimation; pulverised digital concrete.", {{
        {"Bits", 2, 16, 10, "bit"}, {"Clock", 300, 40000, 18000, "Hz", true},
        {"Dither", 0, 100, 8, "%"}, {"Jitter", 0, 100, 15, "%"}, blend }} },
    { "slew", "Corrosion", "Asymmetric slew-rate distortion; edges drag through corroded pipes.", {{
        {"Rise", 20, 30000, 1800, "/s", true}, {"Fall", 20, 30000, 900, "/s", true},
        {"Memory", 0, 100, 30, "%"}, {"Grain", 0, 100, 20, "%"}, blend }} },
    { "magnet", "Iron Memory", "Stateful hysteresis with remanence; magnetised steel remembers each excursion.", {{
        {"Field", 0.5f, 10, 2, "x", true}, {"Coercion", 0.01f, 0.95f, 0.35f, ""},
        {"Remanence", 0, 0.95f, 0.45f, ""}, {"Inertia", 0.1f, 30, 2, "ms", true}, blend }} },
    { "scream", "Pressure Valve", "Envelope-driven resonant state-variable filter; a valve on the edge of rupture.", {{
        {"Cutoff", 60, 14000, 4200, "Hz", true}, {"Resonance", 0.5f, 14, 2, "Q", true},
        {"Follow", -4, 4, 0.5f, "oct"}, {"Mode", 0, 100, 15, "%"}, blend }} },
    { "throat", "Meat Throat", "Three parallel vocal formants; a drowned organism finding its voice.", {{
        {"Vowel", 0, 100, 35, "%"}, {"Throat", 0.5f, 2, 1, "x", true},
        {"Resonance", 1, 14, 4, "Q", true}, {"Gurgle", 0, 100, 15, "%"}, blend }} },
    { "phase", "Shrapnel", "Four dispersive all-pass stages; transients splinter without a duplicate waveshaper.", {{
        {"Frequency", 30, 10000, 900, "Hz", true}, {"Spread", 1, 4, 1.7f, "x"},
        {"Motion", 0, 100, 25, "%"}, {"Rate", 0.05f, 12, 0.4f, "Hz", true}, blend }} },
    { "shift", "Spectral Shear", "Hilbert single-sideband frequency shifting; partials lose their harmonic alignment.", {{
        {"Shift", -1000, 1000, 31, "Hz"}, {"Sideband", -1, 1, 1, ""},
        {"Flutter", 0, 100, 10, "%"}, {"Rate", 0.1f, 20, 1.3f, "Hz", true}, blend }} },
    { "harmonic", "Bone Polynomial", "Independent second, third and fifth Chebyshev harmonics; a brittle harmonic skeleton.", {{
        {"Second", 0, 100, 20, "%"}, {"Third", 0, 100, 25, "%"},
        {"Fifth", 0, 100, 10, "%"}, {"Excitation", 0.1f, 2, 0.8f, "x"}, blend }} },
    { "delay", "Goo Reservoir", "Fractional stereo feedback delay; filtered echoes rot and cross-feed in the sump.", {{
        {"Time", 10, 2000, 375, "ms", true}, {"Feedback", 0, 150, 38, "%"},
        {"Damping", 120, 18000, 6500, "Hz", true}, {"Drift", 0, 100, 12, "%"},
        {"Blend", 0, 100, 30, "%"} }} }
}};
}
