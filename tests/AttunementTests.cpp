#include "Attunement.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

using namespace oppressor;
namespace
{
int checks = 0;
void check(bool ok, const std::string& why) { ++checks; if (!ok) throw std::runtime_error(why); }
constexpr int scales[8][12] {
    {0,2,4,5,7,9,11}, {0,2,3,5,7,9,10}, {0,1,3,5,7,8,10}, {0,2,4,6,7,9,11},
    {0,2,4,5,7,9,10}, {0,2,3,5,7,8,10}, {0,1,3,5,6,8,10}, {0,1,2,3,4,5,6,7,8,9,10,11}
};
void play(Attunement& a, int note, int channel = 1)
{
    a.noteOn(channel, note, 100); a.advance(2400); a.noteOff(channel, note); a.advance(2400);
}
void settle(Attunement& a) { a.advance(6400); a.advance(6400); }
int degree(int mode, int index, int root)
{
    const int count = mode == 7 ? 12 : 7;
    return root + 12 * (index / count) + scales[mode][index % count];
}

// Known pitch sets and melodic phrases must reach all 32 states through actual note analysis.
void matrix()
{
    std::set<int> reached;
    for (int mode = 0; mode < 8; ++mode) for (int contour = 0; contour < 4; ++contour)
    {
        Attunement a; a.prepare(48000);
        const int count = mode == 7 ? 12 : 7;
        if (contour == 0)
        {
            for (int n = 0; n < count; ++n) play(a, degree(mode, n, 48));
            for (int n = 0; n < 48; ++n) play(a, 48);
        }
        else if (contour == 1)
        {
            for (int n = 0; n <= count; ++n) play(a, degree(mode, n, 48));
            for (int n = count - 1; n >= 0; --n) play(a, degree(mode, n, 48));
        }
        else if (contour == 2)
        {
            if (mode == 7) for (int n : { 0,4,8,1,5,9,2,6,10,3,7,11,0 }) play(a, 48 + n);
            else for (int index : { 0,2,4,1,3,5,2,4,6,3,5,7,0 }) play(a, degree(mode, index, 48));
        }
        else
        {
            for (int n = 0; n < 3; ++n)
            {
                for (int i = 0; i < count; ++i) a.noteOn(1, degree(mode, i, 48), 100);
                a.advance(4800);
                for (int i = 0; i < count; ++i) a.noteOff(1, degree(mode, i, 48));
                a.advance(4800);
            }
        }
        settle(a);
        auto r = a.reading();
        const auto description = std::string(attunementModes[(size_t) mode]) + " / " + attunementContours[(size_t) contour];
        check(r.active, description + " incorrectly idle");
        check(r.emotion == mode * 4 + contour, description + " produced " + attunementEmotions[(size_t) r.emotion]);
        check(r.tonic == 0, description + " tonic was not C");
        check(r.confidence >= 70 && r.melodicity >= 0 && r.melodicity <= 100, description + " invalid confidence or melody");
        reached.insert(r.emotion);
    }
    check(reached.size() == 32, "Not all 32 emotions are reachable");
}

// Note lifetime spans channels, overlapping presses and sustain; release and silence must clear activity.
void lifetime()
{
    Attunement a; a.prepare(48000); settle(a); check(!a.reading().active, "No-MIDI state must wait");
    a.noteOn(1, 60, 100); a.noteOn(2, 60, 100); settle(a);
    a.noteOff(1, 60); a.advance(48000 * 4); check(a.reading().active, "Channel 1 release killed channel 2 note");
    a.noteOff(2, 60); a.advance(48000 * 3); check(!a.reading().active, "Released MIDI did not become idle");
    a.noteOn(1, 64, 100); a.sustain(1, true); a.noteOff(1, 64); a.advance(48000 * 10);
    check(a.reading().active, "Sustained note incorrectly timed out");
    a.sustain(1, false); a.advance(6400);
    check(a.reading().active, "Long-held note lost its release grace interval");
    a.advance(48000 * 3); check(!a.reading().active, "Pedal-up did not release note");
    a.noteOn(1, 60, 100); a.noteOn(1, 60, 90); a.noteOff(1, 60); a.advance(48000 * 3);
    check(a.reading().active, "Overlapping note-on lifetime lost");
    a.noteOff(1, 60); a.advance(48000 * 3); check(!a.reading().active, "Overlapping note not released");
    a.noteOn(16, 127, 127); a.sustain(16, true); a.allNotesOff(16, true); a.advance(48000 * 3);
    check(!a.reading().active, "All Sound Off did not clear pedal-held notes");
    a.noteOn(0, -1, 100); a.noteOn(17, 128, 100); a.noteOff(0, -1); a.sustain(17, true); settle(a);
    check(!a.reading().active, "Invalid MIDI altered activity");
    a.reset(); check(!a.reading().active, "Reset left stale emotion activity");
}

// Modal analysis should transpose and survive a rolling history rather than assuming C or a fixed clip length.
void transposeAndWindow()
{
    for (int root = 0; root < 12; ++root)
    {
        Attunement a; a.prepare(44100);
        for (int i = 0; i < 7; ++i) play(a, 48 + root + scales[5][i]);
        settle(a); check(a.reading().mode() == 5 && a.reading().tonic == root, "Minor mode did not transpose");
    }
    Attunement a; a.prepare(48000);
    for (int i = 0; i < 200; ++i) play(a, degree(0, i % 8, 48));
    settle(a); check(a.reading().active && a.reading().emotion < 32, "History wrap failed");
    a.advance(48000 * 3);
    for (int i = 0; i < 7; ++i) play(a, 50 + scales[1][i]);
    settle(a); check(a.reading().mode() == 1 && a.reading().tonic == 2, "Fresh phrase inherited old tonal centre");
}

// Exactly eight analysis ticks per second, independent of sample rate, zero blocks or block partitioning.
void cadence()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int block : { 1, 128, 4097, 384000 })
    {
        Attunement a; a.prepare(rate); a.noteOn(1, 60, 100);
        a.advance(0); check(a.analysisCount() == 0, "Zero block advanced analysis");
        const int length = int(rate) * 2;
        for (int offset = 0; offset < length; offset += block)
        {
            const auto size = std::min(block, length - offset);
            a.advance(size);
            const auto expected = uint64_t(double(offset + size) * 8 / rate);
            check(a.analysisCount() == expected, "Attunement cadence depends on block size");
        }
        check(a.analysisCount() == 16, "Attunement did not update at 8Hz");
    }
    Attunement a; a.prepare(48000); a.noteOn(1, 60, 100);
    a.advance(5999); check(a.analysisCount() == 0 && !a.reading().active, "Attunement updated before 125ms");
    a.advance(1); check(a.analysisCount() == 1 && a.reading().active, "Attunement missed 125ms boundary");
    a.advance(0); check(a.analysisCount() == 1, "Zero block duplicated a tick");
}
}
int main()
{
    try
    {
        matrix(); lifetime(); transposeAndWindow(); cadence();
        std::cout << "PASS: " << checks << " MIDI attunement assertions; 32 reachable states, modes, contours, note lifetime and transposition.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << "FAIL after " << checks << " checks: " << e.what() << '\n'; return 1; }
}
