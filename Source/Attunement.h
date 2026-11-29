#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace oppressor
{
// Eight inferred tonal families x four melodic behaviours produce exactly 32 discrete emotions.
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
    int mode() const noexcept { return emotion / 4; }
    int contour() const noexcept { return emotion % 4; }
};

// Fixed storage and a single atomic publication keep MIDI analysis independent of the GUI and DSP.
class Attunement
{
public:
    static constexpr int updateRateHz = 8;
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    void advance(int samples) noexcept;
    void noteOn(int channel, int note, int velocity) noexcept;
    void noteOff(int channel, int note) noexcept;
    void sustain(int channel, bool down) noexcept;
    void allNotesOff(int channel, bool immediate = false) noexcept;
    AttunementReading reading() const noexcept;
    uint64_t analysisCount() const noexcept { return updates.load(std::memory_order_relaxed); }
private:
    struct Key { uint8_t presses = 0, velocity = 0; };
    struct Onset { double time = -100; int note = 0; float weight = 0; };
    void analyse() noexcept;
    void publish(const AttunementReading&) noexcept;
    static bool valid(int channel, int note) noexcept;
    std::array<std::array<Key, 128>, 16> keys {};
    std::array<bool, 16> pedals {};
    std::array<Onset, 64> history {};
    int cursor = 0, sounding = 0, pending = -1, confirmations = 0;
    double sr = 48000, now = 0, lastEvent = -100;
    uint64_t sampleClock = 0, nextTick = 1;
    std::atomic<uint64_t> updates { 0 };
    std::atomic<uint32_t> display { 0 };
};
}
