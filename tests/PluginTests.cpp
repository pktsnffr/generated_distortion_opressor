#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_graphics/juce_graphics.h>
#include <iostream>
#include <stdexcept>

namespace
{
int checks = 0;
void check(bool condition, const char* message)
{ ++checks; if (!condition) throw std::runtime_error(message); }
void set(OppressorProcessor& p, const juce::String& id, float value)
{
    auto* parameter = p.state.getParameter(id);
    check(parameter != nullptr, "Missing parameter"); parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}
void hostTests()
{
    OppressorProcessor p;
    check(p.getParameters().size() == 97, "Expected 97 host parameters");
    check(p.state.getRawParameterValue("meltdown")->load() == 0, "Meltdown must default off");
    check(!p.moveLayer(13, 0), "Locked route moved");
    set(p, "lock", 0); check(p.moveLayer(13, 0), "Unlocked route did not move");
    check(p.getOrder()[0] == 13, "Wrong route published");
    set(p, "organics", 73); set(p, "death", 64); set(p, OppressorProcessor::layerParam(5, 0), 4);
    juce::MemoryBlock state; p.getStateInformation(state);
    OppressorProcessor restored; restored.setStateInformation(state.getData(), (int) state.getSize());
    check(restored.getOrder() == p.getOrder(), "Route not recalled");
    check(restored.state.getRawParameterValue("organics")->load() == 73, "Organics not recalled");
    check(restored.state.getRawParameterValue("death")->load() == 64, "Death not recalled");
    check(restored.state.getRawParameterValue(OppressorProcessor::layerParam(5, 0))->load() == 4, "Layer controls not recalled");
    restored.setStateInformation("invalid", 7);
    check(restored.getOrder() == p.getOrder(), "Invalid state damaged route");
    for (int channels : { 1, 2 })
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add(channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        layout.outputBuses = layout.inputBuses;
        check(restored.setBusesLayout(layout), "Mono/stereo layout rejected");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            restored.prepareToPlay(rate, 128);
            check(restored.getLatencySamples() > 0, "Oversampling latency not reported");
            juce::AudioBuffer<float> audio(channels, 4097); juce::MidiBuffer midi;
            for (int c = 0; c < channels; ++c) for (int i = 0; i < audio.getNumSamples(); ++i)
                audio.setSample(c, i, 0.4f * std::sin(float(i * 2 * oppressor::pi * 213 / rate)));
            restored.processBlock(audio, midi);
            for (int c = 0; c < channels; ++c) for (int i = 0; i < audio.getNumSamples(); ++i)
                check(std::isfinite(audio.getSample(c, i)) && std::abs(audio.getSample(c, i)) <= 0.98001f, "Invalid hosted audio");
            set(restored, "lock", 0); restored.moveLayer(0, 13);
            for (int b = 0; b < 6; ++b) { audio.clear(); audio.setSample(0, 0, 0.2f); restored.processBlock(audio, midi); }
            restored.releaseResources();
        }
    }
    restored.restoreFactory();
    check(restored.getOrder() == oppressor::Settings().order, "Factory route reset failed");
    check(restored.state.getRawParameterValue("meltdown")->load() == 0, "Factory reset left Meltdown on");
}

// Optional software-rendered editor captures also exercise component creation, resizing and destruction.
void renderUi(const juce::File& directory)
{
    directory.createDirectory();
    OppressorProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    editor->setSize(1320, 980);
    juce::Image fleshBefore;
    for (bool meltdown : { false, true })
    {
        set(p, "meltdown", meltdown ? 1.0f : 0.0f); set(p, "death", 88);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(100);
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        check(image.isValid(), "Editor render failed");
        for (auto* child : editor->getChildren()) if (auto* dial = dynamic_cast<RelicDial*>(child))
            if (bool(dial->slider.getProperties()["organ"]))
            {
                const auto flesh = dial->createComponentSnapshot(dial->getLocalBounds());
                if (!meltdown) fleshBefore = flesh;
                else
                {
                    bool identical = true;
                    for (int y = 0; y < flesh.getHeight(); ++y) for (int x = 0; x < flesh.getWidth(); ++x)
                        identical = identical && flesh.getPixelAt(x, y) == fleshBefore.getPixelAt(x, y);
                    check(identical, "Meltdown altered Organics' fixed palette");
                }
            }
        auto out = directory.getChildFile(meltdown ? "meltdown.png" : "normal.png").createOutputStream();
        check(out != nullptr && juce::PNGImageFormat().writeImageToStream(image, *out), "Editor PNG write failed");
    }
    editor->setSize(1120, 760);
    check(editor->createComponentSnapshot(editor->getLocalBounds()).isValid(), "Minimum editor size failed");
}
}
int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    try
    {
        hostTests();
        if (argc == 3 && juce::String(argv[1]) == "--render") renderUi(juce::File(juce::String(argv[2])));
        std::cout << "PASS: " << checks << " plugin assertions: automation, state, routes, layouts, oversampling and audio.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
