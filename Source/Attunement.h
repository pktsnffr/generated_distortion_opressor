#pragma once
#include <array>
#include <atomic>
#include <complex>
#include <cstdint>
#include <vector>

namespace oppressor
{
// Eight tonal families and four audio-contour categories retain the 32 existing emotes.
inline constexpr std::array<const char*, 8> attunementModes {
    "Ionian", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Locrian", "Chromatic"
};
inline constexpr std::array<const char*, 4> attunementContours { "Held", "Flowing", "Angular", "Fractured" };
inline constexpr std::array<const char*, 32> attunementEmotions {
    "Content", "Joyful", "Exhilarated", "Ecstatic",
    "Resolute", "Curious", "Defiant", "Feral",
    "Wary", "Ominous", "Wrathful", "Possessed",
    "Dreaming", "Wonderstruck", "Weightless", "Transcendent",
    "Wry", "Playful", "Swaggering", "Reckless",
    "Pensive", "Mournful", "Desolate", "Grieving",
    "Uneasy", "Paranoid", "Dreadful", "Terrified",
    "Numb", "Conflicted", "Fractured", "Unhinged"
};
struct AttunementReading
{
    int emotion = 0, tonic = 0, confidence = 0, melodicity = 0;
    bool active = false;
    float averageToneHz = 0;
    int mode() const noexcept { return emotion / 4; }
    int contour() const noexcept { return emotion % 4; }
};

// Prepared FFT storage is reused at 8 Hz; the audio tap is read-only and has no MIDI input.
class Attunement
{
public:
    static constexpr int updateRateHz = 8;
    void prepare(double sampleRate);
    void reset() noexcept;
    void process(const float* left, const float* right, int samples) noexcept;
    void processFrame(float left, float right) noexcept;
    AttunementReading reading() const noexcept;
    uint64_t analysisCount() const noexcept { return updates.load(std::memory_order_relaxed); }

private:
    void analyse() noexcept;
    void transform() noexcept;
    void publish(const AttunementReading&) noexcept;
    std::array<std::vector<float>, 2> ring;
    std::vector<std::complex<float>> scratch, twiddles;
    std::vector<float> window, power;
    std::vector<unsigned> reverse;
    std::array<float, 12> chroma {};
    std::array<int, 16> pitchTrail {};
    size_t fftSize = 0, writePosition = 0, pitchPosition = 0;
    double sr = 48000, hopEnergy = 0;
    uint64_t sampleClock = 0, nextTick = 1, nextBoundary = 6000;
    unsigned hopSamples = 0;
    float averageTone = 0, averageFlatness = 0;
    int anchor = -1, silentTicks = 0, pending = -1, confirmations = 0;
    std::atomic<uint64_t> updates { 0 }, display { 0 };
};
}
