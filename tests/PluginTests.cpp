#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DisplayFormat.h"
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
void savePng(const juce::File& file, const juce::Image& image)
{
    // JUCE streams append to existing files by default; truncate so captures always belong to this run.
    auto stream = file.createOutputStream();
    check(stream != nullptr && stream->setPosition(0) && stream->truncate().wasOk(), "PNG stream could not be reset");
    check(juce::PNGImageFormat().writeImageToStream(image, *stream), "PNG write failed");
}
void checkPrecision(const juce::String& text)
{
    const int point = text.indexOfChar('.');
    if (point < 0) return;
    int digits = 0;
    for (int i = point + 1; i < text.length() && juce::CharacterFunctions::isDigit(text[i]); ++i) ++digits;
    check(digits <= 3, "A displayed value exceeds three decimal places");
}

// Formatting is checked at the host API, not only the visible slider, and never quantises stored parameters.
void displayTests()
{
    check(formatNumber(1.234567) == "1.235", "Three-place rounding failed");
    check(formatNumber(1.414) == "1.414", "Useful third digit was lost");
    check(formatNumber(12.3000) == "12.3" && formatNumber(-0.000001) == "0", "Trailing/negative zero cleanup failed");
    OppressorProcessor p;
    for (auto* parameter : p.getParameters())
        for (float v : { 0.0f, 0.000123456f, 0.123456f, 0.777777f, 1.0f }) checkPrecision(parameter->getText(v, 128));
    set(p, OppressorProcessor::layerParam(4, 1), 1.4142135f);
    check(std::abs(p.state.getRawParameterValue(OppressorProcessor::layerParam(4, 1))->load() - 1.4142135f) < 0.00001f,
          "Display formatting quantised the actual parameter");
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
    // Cancelling a reorder during its fade must return to the original route at full level.
    OppressorProcessor cancelled;
    set(cancelled, "lock", 0); set(cancelled, "wet", 0); set(cancelled, "output", 0);
    cancelled.prepareToPlay(48000, 64);
    juce::AudioBuffer<float> held(2, 64); juce::MidiBuffer empty;
    cancelled.moveLayer(13, 0);
    for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill(held.getWritePointer(c), 0.2f, 64);
    cancelled.processBlock(held, empty); cancelled.moveLayer(13, 13);
    for (int i = 0; i < 10; ++i)
    {
        for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill(held.getWritePointer(c), 0.2f, 64);
        cancelled.processBlock(held, empty);
    }
    check(cancelled.outputLevel() > 0.15f, "Cancelled route change left output muted");
}

// The analyser must see final audible samples (not input or MIDI) while leaving those samples unchanged.
void audioTapTests()
{
    OppressorProcessor withMidi, withoutMidi;
    check(!withMidi.acceptsMidi() && !withMidi.producesMidi(), "Effect should not request MIDI");
    withMidi.prepareToPlay(48000, 128); withoutMidi.prepareToPlay(48000, 128);
    oppressor::Attunement reference; reference.prepare(48000);
    juce::AudioBuffer<float> audio(2, 4800), comparison(2, 4800); juce::MidiBuffer midi, empty;
    for (int frame = 0; frame < 12; ++frame)
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 4800; ++i)
            audio.setSample(c, i, 0.2f * std::sin(float((frame * 4800 + i) * 2 * oppressor::pi * 440 / 48000)));
        comparison.makeCopyOf(audio);
        midi.addEvent(juce::MidiMessage::noteOn(1, frame + 48, (juce::uint8) 100), 100);
        withMidi.processBlock(audio, midi); withoutMidi.processBlock(comparison, empty);
        reference.process(audio.getReadPointer(0), audio.getReadPointer(1), audio.getNumSamples());
        check(midi.isEmpty(), "Ignored MIDI leaked to output");
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 4800; ++i)
            check(audio.getSample(c, i) == comparison.getSample(c, i), "MIDI changed output audio");
    }
    const auto actual = withMidi.attunementReading(), expected = reference.reading();
    check(actual.active && actual.averageToneHz > 40, "Audio alone did not drive Attunement");
    check(actual.emotion == expected.emotion && actual.averageToneHz == expected.averageToneHz,
          "Attunement did not analyse the exact final output");
    check(actual.emotion == withoutMidi.attunementReading().emotion, "MIDI influenced the audio emote");

    // Loud input with enough attenuation must be silent to the monitor: it is an output tap.
    OppressorProcessor attenuated;
    for (int l = 0; l < oppressor::layerCount; ++l) set(attenuated, OppressorProcessor::enableParam(l), 0);
    set(attenuated, "input", -60); set(attenuated, "output", -60); set(attenuated, "wet", 100);
    attenuated.prepareToPlay(48000, 128);
    for (int block = 0; block < 10; ++block)
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 4800; ++i)
            audio.setSample(c, i, 0.5f * std::sin(float(i * 2 * oppressor::pi * 440 / 48000)));
        attenuated.processBlock(audio, empty);
    }
    check(!attenuated.attunementReading().active, "Attunement listened before output gain");
    OppressorProcessor notesOnly; notesOnly.prepareToPlay(48000, 128);
    audio.clear(); midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
    notesOnly.processBlock(audio, midi);
    check(!notesOnly.attunementReading().active, "MIDI alone activated audio Attunement");
}

// Optional software-rendered editor captures also exercise component creation, resizing and destruction.
void renderUi(const juce::File& directory)
{
    directory.createDirectory();
    OppressorProcessor p;
    p.prepareToPlay(48000, 128);
    // Feed a real audio melody so captures show the final output's measured spectral tone.
    juce::AudioBuffer<float> signal(2, 4800); juce::MidiBuffer notes;
    for (int note : { 60,62,64,65,67,69,71,72,71,69,67,65,64,62,60 })
    {
        const auto hz = 440 * std::pow(2.0, double(note - 69) / 12);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 4800; ++i)
            signal.setSample(c, i, float(0.2 * std::sin(2 * oppressor::pi * hz * i / 48000)));
        p.processBlock(signal, notes);
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    editor->setSize(1320, 980);
    auto* attunement = editor->findChildWithID("attunement");
    check(attunement != nullptr && attunement->getBounds() == juce::Rectangle<int>(20, 14, 128, 128), "Attunement is not a top-left 128x128 canvas");
    check(dynamic_cast<AttunementWindow*>(attunement)->refreshIntervalMs() == 125, "Attunement UI timer is not 8Hz");
    int dialCount = 0;
    std::function<void(juce::Component&)> inspect = [&](juce::Component& c)
    {
        if (auto* dial = dynamic_cast<RelicDial*>(&c))
        {
            ++dialCount; checkPrecision(dial->slider.getTextFromValue(dial->slider.getValue()));
            check(dial->slider.getNumDecimalPlacesToDisplay() <= 3, "Slider permits excessive decimal places");
        }
        for (auto* child : c.getChildren()) inspect(*child);
    };
    inspect(*editor); check(dialCount == 79, "Expected all 79 dials across fourteen layers and globals");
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
        savePng(directory.getChildFile(meltdown ? "meltdown.png" : "normal.png"), image);
    }
    editor->setSize(1120, 760);
    check(attunement->getBounds() == juce::Rectangle<int>(20, 14, 128, 128), "Attunement resized or moved at minimum editor size");
    check(editor->createComponentSnapshot(editor->getLocalBounds()).isValid(), "Minimum editor size failed");
    // Render the 32 actual emotes and verify distinct portrait pixels, independently of text labels.
    juce::Image atlas(juce::Image::RGB, 8 * 128, 4 * 128, true);
    std::array<juce::Image, 32> portraits;
    for (int state = 0; state < 32; ++state)
    {
        juce::Image emote(juce::Image::RGB, 128, 128, true); juce::Graphics glyph(emote);
        AttunementWindow::drawEmote(glyph, { state, 0, 95, 75, true, 440 }, MillPalette::get(false));
        portraits[(size_t) state] = emote.getClippedImage({ 5, 23, 118, 73 });
        for (int earlier = 0; earlier < state; ++earlier)
        {
            bool distinct = false;
            for (int y = 0; y < 73 && !distinct; ++y) for (int x = 0; x < 118 && !distinct; ++x)
                distinct = portraits[(size_t) earlier].getPixelAt(x, y) != portraits[(size_t) state].getPixelAt(x, y);
            check(distinct, "Two emotional states use the same portrait");
        }
        juce::Graphics sheet(atlas); sheet.drawImageAt(emote, (state / 4) * 128, (state % 4) * 128);
    }
    savePng(directory.getChildFile("attunement-32.png"), atlas);
}
}
int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    try
    {
        hostTests(); audioTapTests(); displayTests();
        if (argc == 3 && juce::String(argv[1]) == "--render") renderUi(juce::File(juce::String(argv[2])));
        std::cout << "PASS: " << checks << " plugin assertions: automation, state, routes, layouts, output-audio attunement and MIDI independence.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
