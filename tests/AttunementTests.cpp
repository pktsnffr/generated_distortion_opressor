#include "Attunement.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

using namespace oppressor;
namespace allocationProbe { thread_local bool enabled = false; thread_local size_t count = 0; }
void* operator new(std::size_t n)
{
    if (allocationProbe::enabled) ++allocationProbe::count;
    if (auto* p = std::malloc(n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
namespace
{
constexpr double pi = 3.14159265358979323846;
int checks = 0;
void check(bool ok, const std::string& why) { ++checks; if (!ok) throw std::runtime_error(why); }
void feed(Attunement& a, double sr, double seconds, const std::vector<double>& tones,
          int block = 257, float gain = 0.2f, int stereo = 0)
{
    const int count = int(std::lround(sr * seconds));
    std::vector<float> left((size_t) count), right((size_t) count);
    uint32_t random = 0x713357ab;
    for (int i = 0; i < count; ++i)
    {
        double x = 0;
        if (tones.empty())
        {
            random ^= random << 13; random ^= random >> 17; random ^= random << 5;
            x = double(random) / 2147483648.0 - 1;
        }
        else for (auto hz : tones) x += std::sin(i * 2 * pi * hz / sr) / std::sqrt(double(tones.size()));
        left[(size_t) i] = float(x * gain); right[(size_t) i] = stereo == 1 ? -left[(size_t) i] : left[(size_t) i];
        if (stereo == 2) left[(size_t) i] = 0;
    }
    const auto saved = left;
    for (int offset = 0; offset < count; offset += block)
        a.process(left.data() + offset, right.data() + offset, std::min(block, count - offset));
    check(left == saved, "Analysis modified its input audio");
}
void silence(Attunement& a, int samples)
{
    const std::vector<float> zero((size_t) samples);
    a.process(zero.data(), nullptr, samples);
}

// Known audio frequencies must produce a meaningful spectral average, not a MIDI-derived guess.
void spectralTests()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Attunement a; a.prepare(sr); silence(a, int(sr));
        check(!a.reading().active, "Silent output is not idle");
        feed(a, sr, 1, { 440 });
        auto r = a.reading();
        check(r.active && std::abs(r.averageToneHz - 440) < 5, "A440 mean tone was not detected");
        check(r.tonic == 9 && r.contour() == 0, "Held A did not produce a stable tonal reading");
        check(r.emotion >= 0 && r.emotion < 32, "Emotion index out of range");
        feed(a, sr, 2, { 2000 });
        check(std::abs(a.reading().averageToneHz - 2000) < 10, "Mean tone did not follow changing audio");
        silence(a, int(sr));
        check(!a.reading().active && a.reading().averageToneHz == 0, "Stopped output did not return to waiting");
    }
    Attunement mixture; mixture.prepare(48000);
    feed(mixture, 48000, 1, { 440, 1760 });
    check(std::abs(mixture.reading().averageToneHz - 1100) < 10, "Equal-power tone mixture did not average correctly");
    Attunement noise; noise.prepare(48000); feed(noise, 48000, 1, {});
    check(noise.reading().mode() == 7 && noise.reading().contour() == 3, "Noise did not produce a fractured/chromatic reading");
    check(noise.reading().averageToneHz > 7000, "Noise mean tone is implausible");
}

// Channel power is combined without cancellation, and Meltdown-scale values do not overflow the analyser.
void robustnessTests()
{
    Attunement mono, opposite, rightOnly, hot;
    for (auto* a : { &mono, &opposite, &rightOnly, &hot }) a->prepare(48000);
    feed(mono, 48000, 1, { 440 });
    feed(opposite, 48000, 1, { 440 }, 257, 0.2f, 1);
    feed(rightOnly, 48000, 1, { 440 }, 257, 0.2f, 2);
    feed(hot, 48000, 1, { 440 }, 257, 1.0e30f);
    const auto reference = mono.reading();
    for (auto* a : { &opposite, &rightOnly, &hot })
    {
        const auto r = a->reading();
        check(r.active && std::abs(r.averageToneHz - reference.averageToneHz) <= 1, "Stereo polarity, one-sided audio or high energy broke the average");
        check(r.emotion == reference.emotion, "Level or stereo polarity changed a held tone's emotion");
    }
    std::vector<float> dc(48000, 0.8f);
    mono.process(dc.data(), nullptr, int(dc.size()));
    check(!mono.reading().active, "DC was mistaken for an audible tone");
    dc[0] = std::numeric_limits<float>::quiet_NaN(); dc[1] = std::numeric_limits<float>::infinity();
    mono.process(dc.data(), nullptr, int(dc.size()));
    check(std::isfinite(mono.reading().averageToneHz), "Non-finite samples escaped analysis safeguards");
    mono.reset(); check(mono.analysisCount() == 0 && !mono.reading().active, "Reset retained stale state");
    feed(mono, 48000, 1, { 261.626 });
    check(std::abs(mono.reading().averageToneHz - 262) < 5, "Reset did not clear the previous spectrum");
}

// Melodic movement is inferred from the actual output spectrum; no note messages are involved.
void motionTests()
{
    Attunement flowing; flowing.prepare(48000);
    for (double hz : {261.626,293.665,329.628,349.228,391.995,440.0,493.883,523.251})
        feed(flowing, 48000, 0.3, { hz });
    check(flowing.reading().contour() == 1, "Scalar output audio was not flowing");
    Attunement angular; angular.prepare(48000);
    for (double hz : {220.0,880.0,261.626,1046.502,293.665,1174.659})
        feed(angular, 48000, 0.35, { hz });
    check(angular.reading().contour() == 2, "Leaping output audio was not angular");
    Attunement a, b; a.prepare(48000); b.prepare(48000);
    feed(a, 48000, 1, { 440, 659.255 }, 1);
    feed(b, 48000, 1, { 440, 659.255 }, 4097);
    check(a.reading().emotion == b.reading().emotion && a.reading().averageToneHz == b.reading().averageToneHz,
          "Analysis depends on audio block partition");
}

// Fixed sample-clock boundaries preserve 8Hz across rates, odd blocks, large blocks and zero blocks.
void cadence()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int block : { 1, 128, 4097, 384000 })
    {
        Attunement a; a.prepare(rate);
        const std::vector<float> zero((size_t) block);
        a.process(zero.data(), nullptr, 0); check(a.analysisCount() == 0, "Zero block advanced analysis");
        const int length = int(rate) * 2;
        for (int offset = 0; offset < length; offset += block)
        {
            const int size = std::min(block, length - offset);
            a.process(zero.data(), nullptr, size);
            check(a.analysisCount() == uint64_t(double(offset + size) * 8 / rate), "Audio analysis cadence drifted");
        }
        check(a.analysisCount() == 16, "Analysis was not 8Hz");
    }
}

void allocationTest()
{
    Attunement analyser; analyser.prepare(48000);
    std::vector<float> signal(48000);
    for (int i = 0; i < 48000; ++i) signal[(size_t) i] = float(0.2 * std::sin(2 * pi * 440 * i / 48000));
    allocationProbe::count = 0; allocationProbe::enabled = true;
    analyser.process(signal.data(), signal.data(), int(signal.size()));
    allocationProbe::enabled = false;
    check(allocationProbe::count == 0, "Audio analysis allocated during playback");
    check(analyser.reading().active && analyser.analysisCount() == 8, "Allocation check did not execute FFT analysis");
}
}
int main()
{
    try
    {
        spectralTests(); robustnessTests(); motionTests(); cadence(); allocationTest();
        std::cout << "PASS: " << checks << " audio-attunement assertions: spectra, stereo, silence, extreme levels, motion and 8Hz cadence.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << "FAIL after " << checks << " checks: " << e.what() << '\n'; return 1; }
}
