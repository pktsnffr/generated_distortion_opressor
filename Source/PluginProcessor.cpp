#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DisplayFormat.h"

juce::String OppressorProcessor::layerParam(int l, int p)
{ return juce::String(oppressor::layers[(size_t) l].id) + "." + juce::String(p); }
juce::String OppressorProcessor::enableParam(int l)
{ return juce::String(oppressor::layers[(size_t) l].id) + ".enabled"; }

// Stable parameter IDs and explicit ranges keep automation and old sessions portable.
juce::AudioProcessorValueTreeState::ParameterLayout OppressorProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout result;
    for (int l = 0; l < oppressor::layerCount; ++l)
    {
        const auto& layer = oppressor::layers[(size_t) l];
        result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { enableParam(l), 1 },
            juce::String(layer.name) + " Enabled", true));
        for (int p = 0; p < oppressor::controlsPerLayer; ++p)
        {
            const auto spec = layer.controls[(size_t) p];
            juce::NormalisableRange<float> range(spec.low, spec.high,
                [spec](float, float, float v) { return spec.from01(v); },
                [spec](float, float, float v) { return spec.to01(v); });
            result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { layerParam(l, p), 1 },
                juce::String(layer.name) + " " + spec.name, range, spec.initial,
                juce::AudioParameterFloatAttributes().withLabel(spec.unit)
                    .withStringFromValueFunction([](float value, int) { return formatNumber(value); })));
        }
    }
    const char* names[] { "Input", "Output", "Wet", "Furnace Macro", "Hammer Macro", "Gears Macro", "Pressure", "Organics", "Death" };
    const float initial[] { 0, -6, 85, 15, 15, 15, 10, 0, 0 };
    for (int g = 0; g < 9; ++g)
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { globalIds[g], 1 }, names[g],
            juce::NormalisableRange<float>(g < 2 ? -60.0f : 0.0f, g == 0 ? 24.0f : (g == 1 ? 12.0f : 100.0f)), initial[g],
            juce::AudioParameterFloatAttributes().withLabel(g < 2 ? "dB" : "%")
                .withStringFromValueFunction([](float value, int) { return formatNumber(value); })));
    result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "meltdown", 1 }, "Meltdown", false));
    result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "lock", 1 }, "Lock layer positions", true));
    result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "sync", 1 }, "Tempo sync", false));
    result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "division", 1 }, "Delay division",
        juce::StringArray { "1/32", "1/16", "1/8", "1/4", "1/4 dotted", "1/2", "1/2 dotted", "1 bar" }, 3));
    return result;
}

OppressorProcessor::OppressorProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "DistortionOppressor", layout())
{
    for (int l = 0; l < oppressor::layerCount; ++l)
    {
        enables[(size_t) l] = state.getRawParameterValue(enableParam(l));
        for (int p = 0; p < oppressor::controlsPerLayer; ++p)
            values[(size_t) l][(size_t) p] = state.getRawParameterValue(layerParam(l, p));
    }
    for (int g = 0; g < 9; ++g) globals[(size_t) g] = state.getRawParameterValue(globalIds[g]);
    meltdown = state.getRawParameterValue("meltdown"); sync = state.getRawParameterValue("sync");
    division = state.getRawParameterValue("division");
    routing.store(pack(oppressor::Settings().order)); activeRoute = routing.load();
}

// A single 56-bit word publishes the entire permutation without locks or partial routes.
uint64_t OppressorProcessor::pack(const std::array<int, oppressor::layerCount>& order) noexcept
{
    uint64_t value = 0;
    for (int i = 0; i < oppressor::layerCount; ++i) value |= uint64_t(order[(size_t) i]) << (i * 4);
    return value;
}
bool OppressorProcessor::unpack(uint64_t value, std::array<int, oppressor::layerCount>& order) noexcept
{
    unsigned seen = 0;
    for (int i = 0; i < oppressor::layerCount; ++i)
    {
        const auto id = int((value >> (i * 4)) & 15);
        if (id >= oppressor::layerCount || (seen & (1u << id)) != 0) return false;
        seen |= 1u << id; order[(size_t) i] = id;
    }
    return true;
}
std::array<int, oppressor::layerCount> OppressorProcessor::getOrder() const noexcept
{
    auto result = oppressor::Settings().order;
    unpack(routing.load(std::memory_order_relaxed), result);
    return result;
}
bool OppressorProcessor::moveLayer(int id, int targetSlot)
{
    if (state.getRawParameterValue("lock")->load() > 0.5f || id < 0 || id >= oppressor::layerCount
        || targetSlot < 0 || targetSlot >= oppressor::layerCount) return false;
    auto order = getOrder();
    const auto from = std::find(order.begin(), order.end(), id);
    if (from == order.end()) return false;
    const int old = int(std::distance(order.begin(), from));
    if (old < targetSlot) std::rotate(from, from + 1, order.begin() + targetSlot + 1);
    else if (old > targetSlot) std::rotate(order.begin() + targetSlot, from, from + 1);
    routing.store(pack(order), std::memory_order_relaxed);
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return true;
}

// Host snapshots read atomic parameter values once per chunk, leaving smoothing to the core.
oppressor::Settings OppressorProcessor::snapshot() const
{
    oppressor::Settings s;
    for (int l = 0; l < oppressor::layerCount; ++l)
    {
        s.enabled[(size_t) l] = enables[(size_t) l]->load() > 0.5f;
        for (int p = 0; p < oppressor::controlsPerLayer; ++p) s.values[(size_t) l][(size_t) p] = values[(size_t) l][(size_t) p]->load();
    }
    s.inputDb = globals[0]->load(); s.outputDb = globals[1]->load(); s.wet = globals[2]->load() * 0.01f;
    s.furnace = globals[3]->load() * 0.01f; s.hammer = globals[4]->load() * 0.01f; s.gears = globals[5]->load() * 0.01f;
    s.pressure = globals[6]->load() * 0.01f; s.organics = globals[7]->load() * 0.01f; s.death = globals[8]->load() * 0.01f;
    s.meltdown = meltdown->load() > 0.5f; s.sync = sync->load() > 0.5f; s.division = int(division->load());
    unpack(activeRoute, s.order);
    return s;
}
bool OppressorProcessor::isBusesLayoutSupported(const BusesLayout& b) const
{
    return b.getMainInputChannelSet() == b.getMainOutputChannelSet()
        && (b.getMainInputChannelSet() == juce::AudioChannelSet::mono() || b.getMainInputChannelSet() == juce::AudioChannelSet::stereo());
}
void OppressorProcessor::prepareToPlay(double sr, int maxBlock)
{
    maximumBlock = std::max(32, maxBlock);
    stereo.setSize(2, maximumBlock);
    oversampling.initProcessing((size_t) maximumBlock);
    activeRoute = routing.load();
    engine.setSettings(snapshot()); engine.prepare(sr * 2);
    attunement.prepare(sr);
    routeGain.reset(sr, 0.004); routeGain.setCurrentAndTargetValue(1);
    setLatencySamples(juce::roundToInt(oversampling.getLatencyInSamples()));
}
void OppressorProcessor::releaseResources() { oversampling.reset(); engine.reset(); attunement.reset(); }

// Oversized host blocks are chunked into preallocated storage; mono inputs are processed safely as dual mono.
void OppressorProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear(); // The audio effect no longer requests or interprets MIDI events.
    const int channels = std::min(2, buffer.getNumChannels());
    if (channels == 0) return;
    // One coherent control/transport snapshot per host block, reused by all preallocated chunks.
    auto settings = snapshot();
    if (auto* head = getPlayHead()) if (auto position = head->getPosition())
        if (auto bpm = position->getBpm()) settings.bpm = *bpm;
    engine.setSettings(settings);
    const auto desiredRoute = routing.load();
    float inPeak = 0, outPeak = 0;
    for (int start = 0; start < buffer.getNumSamples(); start += maximumBlock)
    {
        const int count = std::min(maximumBlock, buffer.getNumSamples() - start);
        if (desiredRoute != activeRoute)
        {
            routeGain.setTargetValue(0);
            if (!routeGain.isSmoothing())
            {
                activeRoute = desiredRoute; routeGain.setTargetValue(1);
                unpack(activeRoute, settings.order); engine.setSettings(settings);
            }
        }
        else if (routeGain.getTargetValue() != 1) routeGain.setTargetValue(1); // A cancelled drag must not leave the fade muted.
        for (int c = 0; c < 2; ++c)
        {
            stereo.copyFrom(c, 0, buffer, std::min(c, channels - 1), start, count);
            inPeak = std::max(inPeak, stereo.getMagnitude(c, 0, count));
        }
        juce::dsp::AudioBlock<float> block(stereo);
        auto part = block.getSubBlock(0, (size_t) count);
        auto up = oversampling.processSamplesUp(part);
        engine.process(up.getChannelPointer(0), up.getChannelPointer(1), int(up.getNumSamples()));
        oversampling.processSamplesDown(part);
        for (int n = 0; n < count; ++n)
        {
            const auto routeLevel = routeGain.getNextValue();
            float final[2] {};
            for (int c = 0; c < channels; ++c)
            {
                const auto out = oppressor::DspEngine::protect(stereo.getSample(c, n) * routeLevel, settings.meltdown);
                final[c] = out;
                buffer.setSample(c, start + n, out); outPeak = std::max(outPeak, std::abs(out));
            }
            // Tap the final post-mix, post-gain, post-protection output in this existing loop.
            attunement.processFrame(final[0], channels == 1 ? final[0] : final[1]);
        }
    }
    inputMeter.store(inPeak); outputMeter.store(outPeak);
}

// XML stores automation plus the route; invalid routes never reach the audio thread.
void OppressorProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty("route", juce::String::toHexString((juce::int64) routing.load()), nullptr);
    tree.setProperty("schema", 1, nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary(*xml, dest);
}
void OppressorProcessor::setStateInformation(const void* data, int bytes)
{
    if (auto xml = getXmlFromBinary(data, bytes)) if (xml->hasTagName(state.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        const auto route = (uint64_t) tree.getProperty("route").toString().getHexValue64();
        std::array<int, oppressor::layerCount> order {};
        if (unpack(route, order)) routing.store(route);
        state.replaceState(tree);
    }
}
void OppressorProcessor::restoreFactory()
{
    for (auto* parameter : getParameters())
    {
        parameter->beginChangeGesture(); parameter->setValueNotifyingHost(parameter->getDefaultValue()); parameter->endChangeGesture();
    }
    routing.store(pack(oppressor::Settings().order));
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}
juce::AudioProcessorEditor* OppressorProcessor::createEditor() { return new OppressorEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OppressorProcessor(); }
