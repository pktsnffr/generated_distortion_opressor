#include "DspEngine.h"
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>

using namespace oppressor;
namespace
{
int checks = 0;
void check(bool result, const std::string& message)
{
    ++checks;
    if (!result) throw std::runtime_error(message);
}
struct Audio
{
    std::vector<float> left, right;
    explicit Audio(int size) : left((size_t) size), right((size_t) size) {}
};
Audio signal(int n, double sr)
{
    Audio a(n);
    for (int i = 0; i < n; ++i)
    {
        auto tone = float(0.24 * std::sin(2 * pi * 317 * i / sr) + 0.11 * std::sin(2 * pi * 1513 * i / sr));
        if (i % 4000 < 8) tone += 0.4f;
        a.left[(size_t) i] = tone; a.right[(size_t) i] = tone * 0.83f;
    }
    return a;
}
Audio render(Settings s, Audio a, double sr = 48000, int block = 257)
{
    DspEngine e; e.setSettings(s); e.prepare(sr);
    for (int i = 0; i < (int) a.left.size(); i += block)
        e.process(a.left.data() + i, a.right.data() + i, std::min(block, int(a.left.size()) - i));
    return a;
}
double difference(const Audio& a, const Audio& b)
{
    double sum = 0;
    for (size_t i = 0; i < a.left.size(); ++i) sum += std::abs(double(a.left[i]) - b.left[i]);
    return sum / double(a.left.size());
}
double energy(const Audio& a)
{
    double sum = 0; for (auto x : a.left) sum += double(x) * x; return sum / double(a.left.size());
}
Settings transparent()
{
    Settings s; s.enabled.fill(false); s.inputDb = s.outputDb = 0; s.pressure = 0; s.wet = 1; return s;
}

// Every layer must transform real audio, and its bypass must recover the original signal.
void layerTests()
{
    const auto source = signal(16000, 48000);
    for (int l = 0; l < layerCount; ++l)
    {
        auto s = transparent(); s.enabled[(size_t) l] = true; s.values[(size_t) l][4] = 100;
        if (l == 13) s.values[13][0] = 37;
        auto out = render(s, source);
        check(difference(out, source) > 0.001, std::string(layers[(size_t) l].name) + " does not transform audio");
        check(energy(out) > 1.0e-8, std::string(layers[(size_t) l].name) + " is silent");
        for (auto x : out.left) check(std::isfinite(x) && std::abs(x) <= 0.98001f, "Layer normal output not protected");
        s.enabled[(size_t) l] = false;
        check(difference(render(s, source), source) < 1.0e-6, "Bypass did not recover input");
    }
}

// A protected reservoir decays; Meltdown must genuinely remove the feedback-energy ceiling.
void feedbackTests()
{
    auto s = transparent(); s.enabled[13] = true; s.values[13] = { 10, 150, 18000, 0, 100 };
    Audio impulse(48000); impulse.left[0] = impulse.right[0] = 0.02f;
    auto safe = render(s, impulse); s.meltdown = true; auto hot = render(s, impulse);
    float safeEnd = 0, hotEnd = 0;
    for (size_t i = 40000; i < hot.left.size(); ++i)
    {
        safeEnd = std::max(safeEnd, std::abs(safe.left[i])); hotEnd = std::max(hotEnd, std::abs(hot.left[i]));
    }
    check(safeEnd < 0.001f, "Protected feedback does not decay");
    check(hotEnd > 1.0f, "Meltdown feedback is still energy capped");
    check(DspEngine::protect(12, true) == 12 && DspEngine::protect(-12, true) == -12, "Meltdown clips finite peaks");
    check(DspEngine::protect(12, false) < 1, "Normal output protection missing");
    check(DspEngine::protect(std::numeric_limits<float>::infinity(), true) == 0, "Infinity not repaired");
    check(DspEngine::protect(std::numeric_limits<float>::quiet_NaN(), true) == 0, "NaN not repaired");

    // Echo onset must follow tempo rather than the free-running time knob.
    s.meltdown = false; s.sync = true; s.bpm = 120; s.division = 1;
    s.values[13] = { 125, 0, 18000, 0, 100 };
    auto tempo = render(s, impulse);
    size_t first = 0; while (first < tempo.left.size() && std::abs(tempo.left[first]) < 0.00001f) ++first;
    check(first >= 5999 && first <= 6001, "Tempo-synced 1/16 delay is not 125ms at 120BPM");
}

// The macros must change their intended sound; arbitrary routes and block partitions must remain valid.
void integrationTests()
{
    auto source = signal(14000, 48000);
    auto s = transparent(); s.enabled[0] = s.enabled[2] = true;
    const auto original = render(s, source);
    std::swap(s.order[0], s.order[2]);
    check(difference(original, render(s, source)) > 0.001, "Route changes do not change audio");
    s = Settings(); s.wet = 1; const auto normal = render(s, source); s.organics = 1;
    std::cout << "Full-wet factory RMS: " << std::sqrt(energy(normal)) << '\n';
    check(energy(normal) > 1.0e-6, "Full wet factory chain is effectively silent");
    check(difference(normal, render(s, source)) > 0.005, "Organics does not influence full pipeline");
    s = transparent(); s.enabled[5] = s.enabled[13] = true; s.values[13][0] = 25;
    const auto living = render(s, source); s.death = 1;
    check(difference(living, render(s, source)) > 0.005, "Death does not crush and feed back");
    s = Settings();
    check(difference(render(s, source, 48000, 1), render(s, source, 48000, 1024)) < 1.0e-7,
          "DSP depends on block partition");
    DspEngine e; s.order.fill(3); e.setSettings(s); e.prepare(48000);
    check(e.settings().order == Settings().order, "Malformed permutation accepted");
    Audio broken(64); broken.left[0] = std::numeric_limits<float>::quiet_NaN();
    e.process(broken.left.data(), broken.right.data(), 64);
    for (auto x : broken.left) check(std::isfinite(x), "NaN escaped audio pipeline");
    check(e.numericalFault(), "Numerical repair not reported");
}

// Extremes exercise both range endpoints, all supported sample rates, and live automation ramps.
void stressTests()
{
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Settings s;
        for (int endpoint = 0; endpoint < 2; ++endpoint)
        {
            for (int l = 0; l < layerCount; ++l) for (int p = 0; p < controlsPerLayer; ++p)
                s.values[(size_t) l][(size_t) p] = endpoint ? layers[(size_t) l].controls[(size_t) p].high : layers[(size_t) l].controls[(size_t) p].low;
            s.organics = s.pressure = s.death = float(endpoint);
            auto out = render(s, signal(4096, rate), rate);
            for (auto x : out.left) check(std::isfinite(x) && std::abs(x) <= 0.98001f, "Range endpoint emitted invalid audio");
        }
        DspEngine e; e.prepare(rate);
        for (int step = 0; step < 24; ++step)
        {
            s.organics = float(step % 2); s.death = float((step / 2) % 2); s.meltdown = step % 3 == 0;
            std::rotate(s.order.begin(), s.order.begin() + 1, s.order.end());
            e.setSettings(s); auto a = signal(128, rate); e.process(a.left.data(), a.right.data(), 128);
            for (auto x : a.left) check(std::isfinite(x), "Live automation emitted non-finite audio");
        }
    }
    Settings silenceSettings;
    check(energy(render(silenceSettings, Audio(4096))) < 1.0e-9, "Default engine generates sound from silence");
}
}
int main()
{
    try
    {
        layerTests(); feedbackTests(); integrationTests(); stressTests();
        std::cout << "PASS: " << checks << " DSP assertions; 14 algorithms, bypass, routes, macros, tempo, limits and sample rates.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << "FAIL after " << checks << " checks: " << e.what() << '\n'; return 1; }
}
