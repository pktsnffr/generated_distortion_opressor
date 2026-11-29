#include "DspEngine.h"
#include <numeric>

namespace oppressor
{
namespace
{
float mix(float a, float b, float p) noexcept { return a + p * (b - a); }
float cycle(float p) noexcept { return p - std::floor(p); }
float sine(float p) noexcept { return std::sin((float) (2 * pi) * p); }
float fold(float x) noexcept { return 1.0f - 4.0f * std::abs(cycle(x * 0.25f + 0.25f) - 0.5f); }
float coefficient(double sr, float ms) noexcept { return 1.0f - std::exp(-1.0f / (float(sr) * ms * 0.001f)); }
}

// Defaults come from the same table used to create automatable host parameters.
Settings::Settings()
{
    for (int i = 0; i < layerCount; ++i)
    {
        order[(size_t) i] = i;
        enabled[(size_t) i] = true;
        for (int j = 0; j < controlsPerLayer; ++j)
            values[(size_t) i][(size_t) j] = layers[(size_t) i].controls[(size_t) j].initial;
    }
}

void Svf::tune(double sampleRate, float frequency, float q) noexcept
{
    const auto g = std::tan((float) pi * std::clamp(frequency, 15.0f, float(sampleRate * 0.42)) / float(sampleRate));
    k = 1.0f / std::max(0.5f, q);
    a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
}
std::array<float, 3> Svf::tick(float x) noexcept
{
    const auto v3 = x - s2, band = a1 * s1 + a2 * v3, low = s2 + a2 * s1 + a3 * v3;
    s1 = 2 * band - s1; s2 = 2 * low - s2;
    return { low, band, x - k * band - low };
}

// All delay and Hilbert storage is allocated before playback; rendering never allocates.
void DspEngine::prepare(double sampleRate)
{
    sr = std::clamp(sampleRate, 8000.0, 768000.0);
    smoothing = coefficient(sr, 12);
    delayTimeCoefficient = coefficient(sr, 80);
    for (auto& d : delay) d.assign((size_t) (sr * 2.5) + 8, 0);
    for (int n = 0; n < 63; ++n)
    {
        const auto m = n - 31;
        const auto window = 0.54 - 0.46 * std::cos(2 * pi * n / 62);
        hilbertTaps[(size_t) n] = m != 0 && m % 2 != 0 ? float(2 / (pi * m) * window) : 0;
    }
    reset();
}
void DspEngine::reset() noexcept
{
    channels = {}; phase = {}; gearPhase = {}; gearPhase2 = {}; shiftPhase = {};
    for (auto& d : delay) std::fill(d.begin(), d.end(), 0);
    delayPos = 0; time = 0; coefficientCountdown = 0; random = 0x713357ab;
    current = target; delayTime = current.values[13][0]; fault.store(false);
    cachedInputDb = current.inputDb; cachedOutputDb = current.outputDb;
    inputGain = std::pow(10.0f, cachedInputDb / 20); outputGain = std::pow(10.0f, cachedOutputDb / 20);
    cachedCrusherBits = std::max(2.0f, current.values[5][0] - 10 * current.death - current.organics * 2);
    crusherLevels = std::pow(2.0f, cachedCrusherBits - 1);
    for (int i = 0; i < layerCount; ++i)
    {
        meters[(size_t) i].store(0);
        bypassGain[(size_t) i] = current.enabled[(size_t) i] ? 1.0f : 0.0f;
    }
}

// Malformed routes are rejected as a whole; parameter range checks do not limit audio energy.
void DspEngine::setSettings(const Settings& incoming) noexcept
{
    target = incoming;
    unsigned seen = 0;
    for (auto id : target.order)
    {
        if (id < 0 || id >= layerCount || (seen & (1u << id)) != 0) { std::iota(target.order.begin(), target.order.end(), 0); break; }
        seen |= 1u << id;
    }
    for (int l = 0; l < layerCount; ++l)
        for (int p = 0; p < controlsPerLayer; ++p)
        {
            auto& value = target.values[(size_t) l][(size_t) p];
            const auto& spec = layers[(size_t) l].controls[(size_t) p];
            value = std::isfinite(value) ? std::clamp(value, spec.low, spec.high) : spec.initial;
        }
    auto unit = [](float x) { return std::isfinite(x) ? std::clamp(x, 0.0f, 1.0f) : 0.0f; };
    target.furnace = unit(target.furnace); target.hammer = unit(target.hammer); target.gears = unit(target.gears);
    target.pressure = unit(target.pressure); target.organics = unit(target.organics); target.death = unit(target.death);
    target.wet = unit(target.wet);
    target.inputDb = std::isfinite(target.inputDb) ? std::clamp(target.inputDb, -60.0f, 24.0f) : 0;
    target.outputDb = std::isfinite(target.outputDb) ? std::clamp(target.outputDb, -60.0f, 12.0f) : -6;
    if (!std::isfinite(target.bpm) || target.bpm < 20 || target.bpm > 400) target.bpm = 120;
    target.division = std::clamp(target.division, 0, 7);
}

// Only non-finite arithmetic is repaired in Meltdown; finite peaks have no ceiling.
float DspEngine::protect(float value, bool meltdown) noexcept
{
    if (!std::isfinite(value)) return 0;
    return meltdown ? value : std::clamp(value, -0.98f, 0.98f);
}
float DspEngine::finite(float x) noexcept
{
    if (std::isfinite(x)) return x;
    fault.store(true, std::memory_order_relaxed);
    return 0;
}
float DspEngine::noise() noexcept
{
    random ^= random << 13; random ^= random >> 17; random ^= random << 5;
    return float(double(random) / 2147483648.0 - 1.0);
}

// Slow coefficient work is amortised; parameter ramps still advance on every oversampled frame.
void DspEngine::updateCoefficients() noexcept
{
    const auto o = current.organics;
    attackCoefficient = coefficient(sr, current.values[1][1]);
    releaseCoefficient = coefficient(sr, current.values[1][2] * (1 + o));
    magnetCoefficient = coefficient(sr, current.values[7][3] * (1 + 3 * o));
    feedbackCoefficient = 1 - std::exp(float(-2 * pi) * current.values[13][2] * (1 - 0.7f * o) / float(sr));
    for (int c = 0; c < 2; ++c)
    {
        auto& ch = channels[(size_t) c];
        auto cutoff = current.values[8][0] * std::pow(2.0f, current.values[8][2] * std::min(2.0f, ch.fast)
                      + o * sine(float(time * 2.3 + c * 0.07)));
        ch.valve.tune(sr, cutoff, current.values[8][1] * (1 + o * 0.5f));
        const float vowels[3][3] {{ 800, 1150, 2900 }, { 350, 1700, 2700 }, { 300, 870, 2250 }};
        const float v = std::clamp(current.values[9][0] * 0.02f + o * 0.4f * sine(float(time * 1.7)), 0.0f, 1.999f);
        const int a = int(v), b = std::min(2, a + 1);
        for (int f = 0; f < 3; ++f)
        {
            const auto freq = mix(vowels[a][f], vowels[b][f], v - float(a)) * current.values[9][1]
                * (1 + (current.values[9][3] * 0.002f + o * 0.2f) * sine(float(time * 4.1 + c * 0.1)));
            ch.formants[(size_t) f].tune(sr, freq, current.values[9][2] + o * 5);
        }
    }
    for (int a = 0; a < 4; ++a)
    {
        const auto freq = current.values[10][0] * std::pow(current.values[10][1], float(a))
            * (1 + (current.values[10][2] * 0.004f + o * 0.3f) * sine(phase[0]));
        const auto t = std::tan(float(pi) * std::min(float(sr * 0.4), freq) / float(sr));
        phaseCoefficients[(size_t) a] = (t - 1) / (t + 1);
    }
}

// Every case is a different algorithm; macro controls bias these algorithms instead of duplicating them.
float DspEngine::renderLayer(int layer, int channel, float x, float organic, float pressure) noexcept
{
    auto& s = channels[(size_t) channel];
    const auto& p = current.values[(size_t) layer];
    switch (layer)
    {
        case 0: // Furnace: biased tanh with asymmetric drive and envelope-dependent supply sag.
        {
            s.sag += float(20 / sr) * (std::abs(x) - s.sag);
            const auto drive = p[0] * (1 + 5 * current.furnace + 2 * pressure + organic)
                / (1 + std::abs(s.sag) * p[3] * 0.04f);
            const auto bias = p[1] + organic * 0.17f * sine(float(time * 0.7));
            const auto d = drive * (x < 0 ? 1 + p[2] * 0.02f : 1);
            return std::tanh(x * d + bias) - std::tanh(bias);
        }
        case 1: // Hammer: a fast-minus-slow envelope isolates strikes before power-law contouring.
        {
            const auto amp = std::abs(x);
            s.fast += (amp > s.fast ? attackCoefficient : releaseCoefficient) * (amp - s.fast);
            s.slow += float(10 / sr) * (amp - s.slow);
            const auto transient = std::max(0.0f, s.fast - s.slow);
            const auto hit = x * (1 + transient * (p[0] + 12 * current.hammer) * (1 + pressure));
            return std::copysign(std::pow(std::abs(hit), p[3] / (1 + organic * 0.3f)), hit);
        }
        case 2: // Razor Fold: a periodic triangle folds peaks, with offset compensation at silence.
        {
            const auto threshold = p[1] * (1 - organic * 0.35f);
            const auto bias = p[2] + organic * 0.2f * sine(float(time * 2.1));
            const auto drive = p[0] * (1 + 2 * current.gears + pressure);
            const auto shaped = x * drive * (x < 0 ? 1 + p[3] * 0.02f : 1) / threshold;
            return threshold * (fold(shaped + bias) - fold(bias));
        }
        case 3: // Diode Wound: full/half rectification, dead band and a dedicated DC blocker.
        {
            const auto z = std::max(0.0f, std::abs(x) - p[1]);
            auto y = mix(x > 0 ? z : 0, z, p[0] * 0.01f) * p[2];
            y = mix(y, x, p[3] * 0.01f * (1 - organic * 0.7f));
            const auto out = y - s.dcX + 0.9995f * s.dcY;
            s.dcX = y; s.dcY = out;
            return out;
        }
        case 4: // Screaming Gears: two detuned, inharmonic carriers multiply rather than reshape input.
        {
            auto& a = gearPhase[(size_t) channel]; auto& b = gearPhase2[(size_t) channel];
            const auto speed = p[0] * (1 + 4 * current.gears) * (1 + p[3] * 0.003f * sine(float(time * 3.7)));
            a = cycle(a + speed / float(sr)); b = cycle(b + speed * p[1] * (1 + organic * 0.013f) / float(sr));
            return x * mix(sine(a), sine(a) * sine(b), p[2] * 0.01f) * (1.6f + pressure);
        }
        case 5: // Rubble: stochastic clocked sample/hold plus quantisation; Death commandeers only this layer and delay.
        {
            const auto levels = crusherLevels;
            s.clock += crusherClock * (1 + noise() * p[3] * 0.008f) / float(sr);
            if (s.clock >= 1)
            {
                s.clock -= std::floor(s.clock);
                s.held = std::round((x + noise() * p[2] * 0.01f / levels) * levels) / levels;
            }
            return s.held;
        }
        case 6: // Corrosion: independent rise/fall derivatives limit slew, never absolute amplitude.
        {
            const auto delta = x - s.slew;
            const auto rate = (delta > 0 ? p[0] : p[1]) / (1 + organic * 12 + p[2] * 0.04f);
            const auto grain = 1 + p[3] * 0.008f * sine(float(time * 67.3));
            s.slew += std::clamp(delta, -rate * grain / float(sr), rate * grain / float(sr));
            return s.slew;
        }
        case 7: // Iron Memory: magnetisation follows a coercive, history-dependent equilibrium.
        {
            const auto direction = x > s.previous ? 1.0f : (x < s.previous ? -1.0f : 0.0f);
            const auto equilibrium = std::tanh((x * p[0] + s.magnet * p[2] - direction * p[1]) * (1 + organic));
            s.magnet += magnetCoefficient * (equilibrium - s.magnet);
            s.previous = x;
            return s.magnet;
        }
        case 8: // Pressure Valve: morph low-pass to band-pass to high-pass around a moving resonance.
        {
            const auto bands = s.valve.tick(x);
            const auto mode = p[3] * 0.02f;
            return mode < 1 ? mix(bands[0], bands[1], mode) : mix(bands[1], bands[2], mode - 1);
        }
        case 9: // Meat Throat: three parallel band-pass resonances model vowel cavities, not a second valve.
        {
            float voice = 0;
            for (int f = 0; f < 3; ++f) voice += s.formants[(size_t) f].tick(x)[1] * (f == 0 ? 0.6f : 0.3f);
            return voice * (3 + 3 * organic);
        }
        case 10: // Shrapnel: a dispersive all-pass cascade smears phase while preserving steady-state magnitude.
        {
            float y = x;
            for (int a = 0; a < 4; ++a)
            {
                const auto out = phaseCoefficients[(size_t) a] * y + s.allpass[(size_t) a];
                s.allpass[(size_t) a] = y - phaseCoefficients[(size_t) a] * out;
                y = out;
            }
            return y;
        }
        case 11: // Spectral Shear: a windowed FIR Hilbert quadrature pair enables single-sideband shifting.
        {
            s.hilbert[(size_t) s.hilbertPos] = x;
            float quadrature = 0;
            // Odd-indexed taps are exactly zero. Keep the same nonzero accumulation order without divisions.
            int read = s.hilbertPos;
            for (int n = 0; n < 63; n += 2)
            {
                quadrature += hilbertTaps[(size_t) n] * s.hilbert[(size_t) read];
                read -= 2; if (read < 0) read += 63;
            }
            const auto delayed = s.hilbert[(size_t) ((s.hilbertPos - 31 + 63) % 63)];
            s.hilbertPos = (s.hilbertPos + 1) % 63;
            auto& angle = shiftPhase[(size_t) channel];
            angle = cycle(angle + (p[0] + (p[2] * 0.3f + organic * 60) * sine(float(time * p[3]))) / float(sr));
            return delayed * std::cos(float(2 * pi) * angle) - quadrature * sine(angle) * p[1];
        }
        case 12: // Bone Polynomial: zero-centred Chebyshev terms add controlled harmonic orders without clipping.
        {
            const auto v = x * p[3] * (1 + pressure + organic * 0.3f);
            const auto v2 = v * v, v3 = v2 * v, v5 = v3 * v2;
            return v + p[0] * 0.01f * (2 * v2) + p[1] * 0.01f * (4 * v3 - 3 * v)
                     + p[2] * 0.01f * (16 * v5 - 20 * v3 + 5 * v);
        }
        case 13: return x; // Stereo reservoir is rendered jointly below, keeping cross-feedback symmetric.
        default: return x;
    }
}

// The serial route processes stereo frames together so rearranging layers changes actual sound.
void DspEngine::process(float* left, float* right, int samples) noexcept
{
    if (delay[0].empty()) return;
    std::array<float, layerCount> peaks {};
    for (int n = 0; n < samples; ++n)
    {
        auto ramp = [this](float& a, float b) { a += smoothing * (b - a); };
        ramp(current.inputDb, target.inputDb); ramp(current.outputDb, target.outputDb); ramp(current.wet, target.wet);
        ramp(current.organics, target.organics); ramp(current.pressure, target.pressure); ramp(current.death, target.death);
        ramp(current.furnace, target.furnace); ramp(current.hammer, target.hammer); ramp(current.gears, target.gears);
        for (int l = 0; l < layerCount; ++l)
        {
            for (int p = 0; p < controlsPerLayer; ++p) ramp(current.values[(size_t) l][(size_t) p], target.values[(size_t) l][(size_t) p]);
            ramp(bypassGain[(size_t) l], target.enabled[(size_t) l] ? 1.0f : 0.0f);
        }
        if (--coefficientCountdown <= 0) { updateCoefficients(); coefficientCountdown = 32; }
        phase[0] = cycle(phase[0] + current.values[10][3] / float(sr));
        // Share frame-wide math between channels and retain exact cached values while controls are stationary.
        if (current.inputDb != cachedInputDb) { cachedInputDb = current.inputDb; inputGain = std::pow(10.0f, cachedInputDb / 20); }
        if (current.outputDb != cachedOutputDb) { cachedOutputDb = current.outputDb; outputGain = std::pow(10.0f, cachedOutputDb / 20); }
        const auto bits = std::max(2.0f, current.values[5][0] - 10 * current.death - current.organics * 2);
        if (bits != cachedCrusherBits) { cachedCrusherBits = bits; crusherLevels = std::pow(2.0f, bits - 1); }
        crusherClock = current.values[5][1] / (1 + 30 * current.death + 2 * current.organics);
        const float dry[2] { finite(left[n]), finite(right[n]) };
        float frame[2] { dry[0] * inputGain * (1 + current.pressure * 3), dry[1] * inputGain * (1 + current.pressure * 3) };
        for (int slot = 0; slot < layerCount; ++slot)
        {
            const int l = target.order[(size_t) slot];
            const auto amount = current.values[(size_t) l][4] * 0.01f * bypassGain[(size_t) l];
            if (l != 13 && bypassGain[(size_t) l] < 0.000001f && !target.enabled[(size_t) l]) continue;
            if (l == 13)
            {
                // Delay time is interpolated; tempo changes and dragging do not jump the read head.
                static constexpr float beats[] { 0.125f, 0.25f, 0.5f, 1, 1.5f, 2, 3, 4 };
                const auto requested = target.sync ? float(60000.0 / target.bpm) * beats[target.division] : current.values[13][0];
                delayTime += delayTimeCoefficient * (std::clamp(requested, 10.0f, 2400.0f) - delayTime);
                float echoes[2] {};
                for (int c = 0; c < 2; ++c)
                {
                    const auto drift = 1 + (current.values[13][3] * 0.00008f + current.organics * 0.012f)
                        * sine(float(time * (0.7 + 0.11 * c)));
                    const auto samplesBack = std::clamp(delayTime * drift * float(sr * 0.001), 1.0f, float(delay[0].size() - 2));
                    auto read = double(delayPos) - samplesBack;
                    if (read < 0) read += double(delay[0].size());
                    const auto a = (size_t) read, b = (a + 1) % delay[0].size();
                    echoes[c] = mix(delay[(size_t) c][a], delay[(size_t) c][b], float(read - double(a)));
                }
                for (int c = 0; c < 2; ++c)
                {
                    auto& state = channels[(size_t) c];
                    state.feedbackLP = finite(state.feedbackLP + feedbackCoefficient * (echoes[1 - c] - state.feedbackLP));
                    auto feedback = current.values[13][1] * 0.01f + current.death * 0.85f + current.pressure * 0.25f;
                    if (!target.meltdown) feedback = std::min(0.94f, feedback);
                    auto recirculating = state.feedbackLP * feedback;
                    if (!target.meltdown) recirculating = protect(recirculating, false);
                    delay[(size_t) c][delayPos] = finite(frame[c] * bypassGain[13] + recirculating);
                    frame[c] = finite(mix(frame[c], echoes[c], amount));
                }
                delayPos = (delayPos + 1) % delay[0].size();
            }
            else
            {
                for (int c = 0; c < 2; ++c)
                {
                    auto transformed = renderLayer(l, c, frame[c], current.organics, current.pressure);
                    if (!std::isfinite(transformed))
                    {
                        // Repair poisoned history after overflow without imposing a finite-amplitude ceiling.
                        channels[(size_t) c] = Channel {};
                        coefficientCountdown = 0; transformed = finite(transformed);
                    }
                    frame[c] = finite(mix(frame[c], transformed, amount));
                }
            }
            peaks[(size_t) l] = std::max(peaks[(size_t) l], std::max(std::abs(frame[0]), std::abs(frame[1])));
        }
        left[n] = protect(finite(mix(dry[0], frame[0], current.wet) * outputGain), target.meltdown);
        right[n] = protect(finite(mix(dry[1], frame[1], current.wet) * outputGain), target.meltdown);
        time += 1 / sr;
    }
    for (int l = 0; l < layerCount; ++l)
        meters[(size_t) l].store(std::max(peaks[(size_t) l], meters[(size_t) l].load(std::memory_order_relaxed) * 0.8f), std::memory_order_relaxed);
}
}
