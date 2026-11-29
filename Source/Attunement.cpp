#include "Attunement.h"
#include <algorithm>
#include <cmath>

namespace oppressor
{
namespace { constexpr double pi = 3.14159265358979323846; }

// Prepare the smallest power-of-two window with roughly 12Hz bins, capped to bound analysis work.
void Attunement::prepare(double rate)
{
    sr = std::isfinite(rate) ? std::clamp(rate, 8000.0, 768000.0) : 48000;
    fftSize = 2048;
    while (fftSize < 4096 && double(fftSize) < sr / 12) fftSize *= 2;
    for (auto& channel : ring) channel.resize(fftSize);
    scratch.resize(fftSize); window.resize(fftSize); reverse.resize(fftSize);
    twiddles.resize(fftSize / 2); power.resize(fftSize / 2 + 1);
    unsigned bits = 0; for (auto n = fftSize; n > 1; n >>= 1) ++bits;
    for (size_t i = 0; i < fftSize; ++i)
    {
        window[i] = float(0.5 - 0.5 * std::cos(2 * pi * double(i) / double(fftSize - 1)));
        unsigned value = (unsigned) i, flipped = 0;
        for (unsigned b = 0; b < bits; ++b) { flipped = (flipped << 1) | (value & 1); value >>= 1; }
        reverse[i] = flipped;
    }
    for (size_t i = 0; i < twiddles.size(); ++i)
        twiddles[i] = { float(std::cos(-2 * pi * double(i) / double(fftSize))), float(std::sin(-2 * pi * double(i) / double(fftSize))) };
    reset();
}
void Attunement::reset() noexcept
{
    for (auto& channel : ring) std::fill(channel.begin(), channel.end(), 0);
    chroma = {}; pitchTrail.fill(-1); writePosition = pitchPosition = 0;
    sampleClock = hopSamples = 0; nextTick = 1; nextBoundary = (uint64_t) std::ceil(sr / updateRateHz);
    hopEnergy = 0; averageTone = averageFlatness = 0; anchor = pending = -1; silentTicks = confirmations = 0;
    updates.store(0, std::memory_order_relaxed); display.store(0, std::memory_order_relaxed);
}

// The wrapper feeds these same final samples to the host. Double energy accumulation tolerates Meltdown peaks.
void Attunement::processFrame(float left, float right) noexcept
{
    if (fftSize == 0) return;
    if (!std::isfinite(left)) left = 0;
    if (!std::isfinite(right)) right = 0;
    ring[0][writePosition] = left; ring[1][writePosition] = right;
    writePosition = (writePosition + 1) & (fftSize - 1);
    hopEnergy += 0.5 * (double(left) * left + double(right) * right);
    ++hopSamples; ++sampleClock;
    if (sampleClock >= nextBoundary)
    {
        analyse(); hopEnergy = 0; hopSamples = 0; ++nextTick;
        nextBoundary = (uint64_t) std::ceil(double(nextTick) * sr / updateRateHz);
        updates.fetch_add(1, std::memory_order_relaxed);
    }
}
void Attunement::process(const float* left, const float* right, int samples) noexcept
{
    if (left == nullptr) return;
    for (int i = 0; i < samples; ++i) processFrame(left[i], right ? right[i] : left[i]);
}

// Twiddles and bit-reversal indices are precomputed; the same scratch array serves both stereo channels.
void Attunement::transform() noexcept
{
    for (size_t width = 2; width <= fftSize; width *= 2)
    {
        const size_t half = width / 2, stride = fftSize / width;
        for (size_t base = 0; base < fftSize; base += width)
            for (size_t j = 0; j < half; ++j)
            {
                const auto even = scratch[base + j];
                const auto odd = scratch[base + j + half] * twiddles[j * stride];
                scratch[base + j] = even + odd; scratch[base + j + half] = even - odd;
            }
    }
}
void Attunement::publish(const AttunementReading& r) noexcept
{
    const auto tone = (uint64_t) std::clamp(std::lround(r.averageToneHz), 0l, 65535l);
    display.store(uint64_t(r.emotion) | (uint64_t(r.tonic) << 5) | (uint64_t(r.confidence) << 9)
                  | (uint64_t(r.melodicity) << 16) | (uint64_t(r.active) << 23) | (tone << 24), std::memory_order_relaxed);
}
AttunementReading Attunement::reading() const noexcept
{
    const auto b = display.load(std::memory_order_relaxed);
    return { int(b & 31), int((b >> 5) & 15), int((b >> 9) & 127), int((b >> 16) & 127),
             (b & (uint64_t(1) << 23)) != 0, float((b >> 24) & 65535) };
}

// Average spectral energy, not the signed waveform mean, describes the output's audible tone.
void Attunement::analyse() noexcept
{
    auto result = reading();
    if (hopSamples == 0 || hopEnergy / hopSamples < 1.0e-10)
    {
        result.active = false; result.confidence = result.melodicity = 0; result.averageToneHz = 0;
        if (++silentTicks >= 4) { chroma = {}; pitchTrail.fill(-1); anchor = pending = -1; averageTone = averageFlatness = 0; }
        publish(result); return;
    }
    silentTicks = 0;
    std::array<double, 2> mean {};
    double peak = 0;
    for (int c = 0; c < 2; ++c)
    {
        for (auto x : ring[(size_t) c]) mean[(size_t) c] += x;
        mean[(size_t) c] /= double(fftSize);
        for (auto x : ring[(size_t) c]) peak = std::max(peak, std::abs(double(x) - mean[(size_t) c]));
    }
    if (peak < 1.0e-8) { result.active = false; result.averageToneHz = 0; publish(result); return; }
    std::fill(power.begin(), power.end(), 0);
    for (int c = 0; c < 2; ++c)
    {
        for (size_t i = 0; i < fftSize; ++i)
        {
            const auto sample = ring[(size_t) c][(writePosition + i) & (fftSize - 1)];
            scratch[reverse[i]] = { float((double(sample) - mean[(size_t) c]) / peak) * window[i], 0 };
        }
        transform();
        for (size_t i = 0; i < power.size(); ++i) power[i] += std::norm(scratch[i]);
    }
    // Add channel powers instead of summing waveforms, so opposite-polarity stereo cannot cancel the monitor.
    const auto binHz = sr / double(fftSize);
    const int first = std::max(1, int(std::ceil(40 / binHz)));
    const int last = std::min(int(fftSize / 2) - 1, int(20000 / binHz));
    double energy = 0, weighted = 0, logarithms = 0; float strongest = 0; int dominantBin = first;
    for (int i = first; i <= last; ++i)
    {
        const auto p = power[(size_t) i];
        energy += p; weighted += p * (i * binHz); logarithms += std::log(std::max(1.0e-20f, p));
        if (p > strongest) { strongest = p; dominantBin = i; }
    }
    if (energy < 1.0e-12) { result.active = false; result.averageToneHz = 0; publish(result); return; }
    const auto centroid = float(weighted / energy);
    const auto flatness = std::clamp(float(std::exp(logarithms / (last - first + 1)) / (energy / (last - first + 1))), 0.0f, 1.0f);
    averageTone = result.active ? averageTone * 0.65f + centroid * 0.35f : centroid;
    averageFlatness = result.active ? averageFlatness * 0.65f + flatness * 0.35f : flatness;
    auto peakFrequency = [&](int i)
    {
        const auto a = std::log(std::max(1.0e-20f, power[(size_t) i - 1]));
        const auto b = std::log(std::max(1.0e-20f, power[(size_t) i]));
        const auto c = std::log(std::max(1.0e-20f, power[(size_t) i + 1]));
        const auto denominator = a - 2 * b + c;
        const auto delta = std::abs(denominator) > 1.0e-8f ? std::clamp(0.5f * (a - c) / denominator, -0.5f, 0.5f) : 0;
        return float((i + delta) * binHz);
    };
    std::array<float, 12> fresh {};
    float tonalEnergy = 0;
    for (int i = first; i <= last; ++i)
    {
        const auto p = power[(size_t) i];
        if (p < strongest * 0.02f || p < power[(size_t) i - 1] || p < power[(size_t) i + 1]) continue;
        const auto frequency = peakFrequency(i);
        if (frequency < 40 || frequency > 5000) continue;
        const auto note = 69 + 12 * std::log2(frequency / 440);
        const auto rounded = int(std::lround(note));
        if (std::abs(note - rounded) > 0.4f) continue;
        fresh[(size_t) ((rounded % 12 + 12) % 12)] += p; tonalEnergy += p;
    }
    for (int pc = 0; pc < 12; ++pc)
        chroma[(size_t) pc] = chroma[(size_t) pc] * 0.85f + (tonalEnergy > 0 ? fresh[(size_t) pc] / tonalEnergy : 0) * 0.15f;
    const auto dominantNote = int(std::lround(69 + 12 * std::log2(std::max(20.0f, peakFrequency(dominantBin)) / 440)));
    if (anchor < 0) anchor = (dominantNote % 12 + 12) % 12;
    pitchTrail[pitchPosition] = flatness < 0.3f && tonalEnergy > energy * 0.02 ? dominantNote : -1;
    pitchPosition = (pitchPosition + 1) % pitchTrail.size();
    static constexpr int scales[7][7] {
        {0,2,4,5,7,9,11}, {0,2,3,5,7,9,10}, {0,1,3,5,7,8,10}, {0,2,4,6,7,9,11},
        {0,2,4,5,7,9,10}, {0,2,3,5,7,8,10}, {0,1,3,5,6,8,10}
    };
    float total = 0; for (auto x : chroma) total += x;
    float best = -100, outsideBest = 1; int mode = 7, tonic = anchor;
    if (total > 0.001f && averageFlatness < 0.3f)
        for (int root = 0; root < 12; ++root) for (int m = 0; m < 7; ++m)
        {
            unsigned mask = 0; for (auto interval : scales[m]) mask |= 1u << ((root + interval) % 12);
            float outside = 0;
            for (int pc = 0; pc < 12; ++pc) if ((mask & (1u << pc)) == 0) outside += chroma[(size_t) pc];
            outside /= total;
            const auto score = 1 - 2.5f * outside + 0.3f * chroma[(size_t) root] / total + (root == anchor ? 0.08f : 0);
            if (score > best) { best = score; mode = m; tonic = root; outsideBest = outside; }
        }
    if (outsideBest > 0.18f || averageFlatness >= 0.3f) mode = 7;
    int previous = -1, changes = 0, steps = 0, distance = 0;
    for (size_t i = 0; i < pitchTrail.size(); ++i)
    {
        const int note = pitchTrail[(pitchPosition + i) % pitchTrail.size()];
        if (note >= 0 && previous >= 0 && note != previous)
        { const auto leap = std::abs(note - previous); distance += leap; ++changes; if (leap <= 2) ++steps; }
        if (note >= 0) previous = note;
    }
    const int contour = averageFlatness >= 0.3f ? 3 : changes == 0 ? 0 : float(distance) / changes <= 2.5f ? 1 : 2;
    const auto candidate = mode * 4 + contour, signature = candidate + tonic * 32;
    if (signature != pending) { pending = signature; confirmations = 1; } else ++confirmations;
    if (!result.active || confirmations >= 2) { result.emotion = candidate; result.tonic = tonic; }
    result.active = true; result.averageToneHz = averageTone;
    result.confidence = int(std::clamp(mode == 7 ? averageFlatness : (1 - outsideBest) * (1 - averageFlatness), 0.0f, 1.0f) * 100);
    result.melodicity = int((changes > 0 ? float(steps) / changes : 1.0f) * (1 - averageFlatness) * 100);
    publish(result);
}
}
