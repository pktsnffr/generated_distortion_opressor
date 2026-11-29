#pragma once
#include "LayerSpecs.h"
#include <atomic>
#include <cstdint>
#include <vector>

namespace oppressor
{
// Settings are copied at block boundaries; no parameter or route allocation occurs in render.
struct Settings
{
    std::array<std::array<float, controlsPerLayer>, layerCount> values {};
    std::array<bool, layerCount> enabled {};
    std::array<int, layerCount> order {};
    float inputDb = 0, outputDb = -6, wet = 0.85f;
    float furnace = 0.15f, hammer = 0.15f, gears = 0.15f, pressure = 0.1f, organics = 0, death = 0;
    bool meltdown = false, sync = false;
    double bpm = 120;
    int division = 3;
    Settings();
};

// TPT state-variable filtering is shared as a primitive, not counted as multiple layers.
struct Svf
{
    float s1 = 0, s2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1;
    void tune(double sr, float frequency, float q) noexcept;
    std::array<float, 3> tick(float x) noexcept;
};

class DspEngine
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void setSettings(const Settings&) noexcept;
    void process(float* left, float* right, int samples) noexcept;
    float activity(int layer) const noexcept { return meters[(size_t) layer].load(); }
    bool numericalFault() const noexcept { return fault.load(); }
    static float protect(float value, bool meltdown) noexcept;
    const Settings& settings() const noexcept { return target; }

private:
    struct Channel
    {
        float fast = 0, slow = 0, sag = 0, slew = 0, magnet = 0, previous = 0;
        float held = 0, clock = 0, dcX = 0, dcY = 0, feedbackLP = 0;
        std::array<float, 4> allpass {};
        std::array<float, 63> hilbert {};
        int hilbertPos = 0;
        Svf valve;
        std::array<Svf, 3> formants;
    };
    float renderLayer(int, int, float, float, float) noexcept;
    void updateCoefficients() noexcept;
    float noise() noexcept;
    float finite(float) noexcept;
    double sr = 96000, time = 0;
    float smoothing = 0.001f, delayTime = 375;
    float delayTimeCoefficient = 0.001f;
    float inputGain = 1, outputGain = 1, cachedInputDb = 0, cachedOutputDb = 0;
    float crusherLevels = 512, cachedCrusherBits = 10, crusherClock = 18000;
    int coefficientCountdown = 0;
    uint32_t random = 0x713357ab;
    Settings target, current;
    std::array<Channel, 2> channels;
    std::array<std::vector<float>, 2> delay;
    size_t delayPos = 0;
    std::array<float, 63> hilbertTaps {};
    std::array<float, 4> phaseCoefficients {};
    std::array<float, 2> phase {}, gearPhase {}, gearPhase2 {}, shiftPhase {};
    float feedbackCoefficient = 0.1f, attackCoefficient = 0.1f, releaseCoefficient = 0.01f;
    float magnetCoefficient = 0.1f;
    std::array<float, layerCount> bypassGain {};
    std::array<std::atomic<float>, layerCount> meters {};
    std::atomic<bool> fault { false };
};
}
