#include "DspEngine.h"
#include "Attunement.h"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

// Offline, deterministic DSP workload: the same executable can be built before/after an optimisation.
int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--analysis")
    {
        // Report analyser cost separately from the DSP comparison, including the periodic FFT burst.
        for (int sr : { 48000, 96000, 192000 })
        {
            oppressor::Attunement analyser; analyser.prepare(sr);
            std::vector<float> tone((size_t) sr * 4);
            for (size_t i = 0; i < tone.size(); ++i) tone[i] = float(0.2 * std::sin(i * 2 * oppressor::pi * 440 / sr));
            const auto start = std::chrono::steady_clock::now(); double longest = 0;
            for (size_t i = 0; i < tone.size(); i += 64)
            {
                const auto before = std::chrono::steady_clock::now();
                analyser.process(tone.data() + i, tone.data() + i, std::min(64, int(tone.size() - i)));
                longest = std::max(longest, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - before).count());
            }
            const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            std::cout << sr << " Hz: " << std::fixed << std::setprecision(3) << ms << " ms / 4s; longest measured block " << longest << " us\n";
        }
        return 0;
    }
    constexpr int rate = 96000, frames = rate * 4, block = 256;
    std::ofstream capture;
    if (argc == 2)
    {
        capture.open(argv[1], std::ios::binary);
        if (!capture.is_open()) { std::cerr << "Could not open capture file\n"; return 1; }
    }
    double checksum = 0;
    for (int scenario = 0; scenario < 3; ++scenario)
    {
        std::array<double, 5> timings {};
        for (int run = 0; run < 5; ++run)
        {
            oppressor::Settings s;
            if (scenario == 1) { s.enabled.fill(false); s.enabled[0] = s.enabled[13] = true; }
            oppressor::DspEngine engine; engine.setSettings(s); engine.prepare(rate);
            std::vector<float> left(frames), right(frames);
            for (int i = 0; i < frames; ++i)
            {
                left[(size_t) i] = float(0.25 * std::sin(i * 2 * oppressor::pi * 217 / rate) + 0.12 * std::sin(i * 2 * oppressor::pi * 1337 / rate));
                right[(size_t) i] = left[(size_t) i] * 0.8f;
            }
            const auto start = std::chrono::steady_clock::now();
            for (int offset = 0; offset < frames; offset += block)
            {
                if (scenario == 2)
                {
                    s.organics = float(0.5 + 0.45 * std::sin(double(offset) / rate));
                    s.inputDb = float(2 * std::sin(double(offset) / rate));
                    s.values[5][0] = 5 + 5 * s.organics;
                }
                engine.setSettings(s);
                engine.process(left.data() + offset, right.data() + offset, std::min(block, frames - offset));
            }
            timings[(size_t) run] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            if (run == 0 && capture.is_open())
            {
                capture.write(reinterpret_cast<const char*>(left.data()), frames * sizeof(float));
                capture.write(reinterpret_cast<const char*>(right.data()), frames * sizeof(float));
                if (!capture) { std::cerr << "Capture write failed\n"; return 1; }
            }
            checksum += left[12345];
        }
        std::sort(timings.begin(), timings.end());
        std::cout << (scenario == 0 ? "full" : scenario == 1 ? "sparse" : "automated") << ": " << std::fixed << std::setprecision(3) << timings[2] << " ms / 4s audio\n";
    }
    std::cout << "checksum: " << checksum << '\n';
}
