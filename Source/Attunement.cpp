#include "Attunement.h"
#include <algorithm>
#include <cmath>

namespace oppressor
{
bool Attunement::valid(int channel, int note) noexcept { return channel >= 1 && channel <= 16 && note >= 0 && note < 128; }
void Attunement::prepare(double rate) noexcept
{
    sr = std::isfinite(rate) ? std::clamp(rate, 8000.0, 768000.0) : 48000;
    reset();
}
void Attunement::reset() noexcept
{
    keys = {}; pedals = {}; history = {};
    cursor = sounding = confirmations = 0; pending = -1;
    now = 0; lastEvent = -100; sampleClock = 0; nextTick = 1;
    updates.store(0, std::memory_order_relaxed); display.store(0, std::memory_order_relaxed);
}

// MIDI sample offsets advance the analysis clock even when no notes arrive and the editor is closed.
void Attunement::advance(int samples) noexcept
{
    if (samples <= 0) return;
    const auto end = sampleClock + (uint64_t) samples;
    // Anchor to absolute sample time: unusual block sizes cannot drift the 125ms cadence or skip ticks.
    for (;;)
    {
        const auto boundary = (uint64_t) std::ceil(double(nextTick) * sr / updateRateHz);
        if (boundary > end) break;
        now = double(boundary) / sr; analyse(); ++nextTick;
        updates.fetch_add(1, std::memory_order_relaxed);
    }
    sampleClock = end; now = double(sampleClock) / sr;
}
void Attunement::noteOn(int channel, int note, int velocity) noexcept
{
    if (!valid(channel, note)) return;
    if (velocity <= 0) { noteOff(channel, note); return; }
    if (sounding == 0 && now - lastEvent > 2)
    {
        // A fresh phrase must not inherit the previous song's key or contour.
        history = {}; cursor = 0; pending = -1; confirmations = 0;
    }
    auto& key = keys[(size_t) channel - 1][(size_t) note];
    if (key.velocity == 0) ++sounding;
    key.presses = uint8_t(std::min(255, int(key.presses) + 1));
    key.velocity = uint8_t(std::clamp(velocity, 1, 127));
    history[(size_t) cursor] = { now, note, 0.5f + float(key.velocity) / 254.0f };
    cursor = (cursor + 1) % int(history.size()); lastEvent = now;
}
void Attunement::noteOff(int channel, int note) noexcept
{
    if (!valid(channel, note)) return;
    auto& key = keys[(size_t) channel - 1][(size_t) note];
    if (key.presses > 0) --key.presses;
    if (key.presses == 0 && !pedals[(size_t) channel - 1] && key.velocity != 0)
    { key.velocity = 0; --sounding; }
    lastEvent = now;
}
void Attunement::sustain(int channel, bool down) noexcept
{
    if (!valid(channel, 0)) return;
    pedals[(size_t) channel - 1] = down;
    if (!down) for (auto& key : keys[(size_t) channel - 1])
        if (key.presses == 0 && key.velocity != 0) { key.velocity = 0; --sounding; }
    lastEvent = now;
}
void Attunement::allNotesOff(int channel, bool immediate) noexcept
{
    if (!valid(channel, 0)) return;
    for (auto& key : keys[(size_t) channel - 1])
    {
        key.presses = 0;
        if ((immediate || !pedals[(size_t) channel - 1]) && key.velocity != 0) { key.velocity = 0; --sounding; }
    }
    if (immediate) pedals[(size_t) channel - 1] = false;
    lastEvent = now;
}

// An atomic packed reading prevents torn combinations of emotion, tonic, confidence and activity.
void Attunement::publish(const AttunementReading& r) noexcept
{
    const auto bits = uint32_t(r.emotion) | (uint32_t(r.tonic) << 5) | (uint32_t(r.confidence) << 9)
                    | (uint32_t(r.melodicity) << 16) | (uint32_t(r.active) << 23);
    display.store(bits, std::memory_order_relaxed);
}
AttunementReading Attunement::reading() const noexcept
{
    const auto bits = display.load(std::memory_order_relaxed);
    return { int(bits & 31), int((bits >> 5) & 15), int((bits >> 9) & 127), int((bits >> 16) & 127), (bits & (1u << 23)) != 0 };
}

// Modal fitting uses recent velocity-weighted pitch classes, held notes and phrase-root evidence.
void Attunement::analyse() noexcept
{
    auto result = reading();
    if (sounding == 0 && now - lastEvent > 2)
    { result.active = false; result.confidence = 0; publish(result); pending = -1; return; }
    std::array<float, 12> histogram {};
    int first = -1, lowest = 128, notes = 0, groups = 0, groupTop = -1, previousTop = -1, transitions = 0, moving = 0, steps = 0;
    float leapSum = 0; double groupTime = -100;
    auto finishGroup = [&]
    {
        if (groupTop < 0) return;
        if (previousTop >= 0)
        {
            const int distance = std::abs(groupTop - previousTop);
            ++transitions; if (distance > 0) ++moving; if (distance > 0 && distance <= 2) ++steps;
            leapSum += std::min(12.0f, float(distance));
        }
        previousTop = groupTop; ++groups;
    };
    for (int i = 0; i < int(history.size()); ++i)
    {
        const auto& event = history[(size_t) ((cursor + i) % int(history.size()))];
        const auto age = now - event.time;
        if (event.weight == 0 || age > 8) continue;
        histogram[(size_t) (event.note % 12)] += event.weight * float(std::exp(-age / 4));
        if (first < 0) first = event.note % 12;
        lowest = std::min(lowest, event.note); ++notes;
        // Simultaneous chord notes are one onset group, not an artificially fast melody.
        if (event.time - groupTime > 0.035)
        {
            finishGroup(); groupTop = event.note; groupTime = event.time;
        }
        else groupTop = std::max(groupTop, event.note);
    }
    finishGroup();
    for (const auto& channel : keys) for (int note = 0; note < 128; ++note)
        if (channel[(size_t) note].velocity != 0)
        {
            histogram[(size_t) (note % 12)] += float(channel[(size_t) note].velocity) / 127.0f * 0.25f;
            lowest = std::min(lowest, note);
        }
    float total = 0; int distinct = 0;
    for (auto weight : histogram) { total += weight; if (weight > 0.02f) ++distinct; }
    if (total <= 0) { publish(result); return; } // Preserve the last face during the release grace interval.
    if (first < 0) first = lowest % 12;
    static constexpr int scales[7][7] {
        {0,2,4,5,7,9,11}, {0,2,3,5,7,9,10}, {0,1,3,5,7,8,10}, {0,2,4,6,7,9,11},
        {0,2,4,5,7,9,10}, {0,2,3,5,7,8,10}, {0,1,3,5,6,8,10}
    };
    float best = -100, bestOutside = 1; int bestMode = 0, tonic = first;
    for (int root = 0; root < 12; ++root) for (int mode = 0; mode < 7; ++mode)
    {
        unsigned mask = 0; for (int interval : scales[mode]) mask |= 1u << ((root + interval) % 12);
        float outside = 0;
        for (int pc = 0; pc < 12; ++pc) if ((mask & (1u << pc)) == 0) outside += histogram[(size_t) pc];
        outside /= total;
        const auto score = 1 - 2.5f * outside + 0.3f * histogram[(size_t) root] / total
                         + (root == first ? 0.11f : 0) + (root == lowest % 12 ? 0.04f : 0);
        if (score > best) { best = score; bestOutside = outside; bestMode = mode; tonic = root; }
    }
    if (bestOutside > 0.18f || distinct >= 10) bestMode = 7;

    // Repetition, step/leap balance and polyphonic onset density determine melodic behaviour.
    const auto chordDensity = notes > 0 ? 1 - float(groups) / float(notes) : 0;
    const auto continuity = transitions > 0 ? 1 - leapSum / (float(transitions) * 12) : 0;
    const auto stepFraction = transitions > 0 ? float(steps) / float(transitions) : 0;
    const auto melodic = std::clamp((0.65f * continuity + 0.35f * stepFraction) * (1 - 0.7f * chordDensity), 0.0f, 1.0f);
    int contour = 0;
    if (transitions >= 2 && float(moving) / float(transitions) >= 0.25f)
        contour = melodic >= 0.65f && chordDensity < 0.4f ? 1 : (melodic >= 0.30f && chordDensity < 0.55f ? 2 : 3);
    else if (chordDensity > 0.55f) contour = 3;
    const int candidate = bestMode * 4 + contour;
    const auto signature = candidate + tonic * 32;
    if (signature != pending) { pending = signature; confirmations = 1; } else ++confirmations;
    // Two agreeing analysis frames suppress flicker; the first phrase can appear immediately.
    if (!result.active || confirmations >= 2) { result.emotion = candidate; result.tonic = tonic; }
    result.active = true;
    const auto confidence = bestMode == 7 ? std::max(float(distinct) / 12, bestOutside / 0.4f)
                                         : (1 - bestOutside) * std::min(1.0f, float(distinct) / 7);
    result.confidence = int(std::clamp(confidence, 0.0f, 1.0f) * 100);
    result.melodicity = int(melodic * 100); publish(result);
}
}
