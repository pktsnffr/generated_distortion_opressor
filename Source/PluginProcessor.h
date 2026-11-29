#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DspEngine.h"
#include "Attunement.h"

// The host wrapper owns automation, oversampling, transport, and atomic routing.
class OppressorProcessor final : public juce::AudioProcessor
{
public:
    OppressorProcessor();
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Distortion Oppressor"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 120; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Factory / The Mill Wakes"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::String layerParam(int layer, int control);
    static juce::String enableParam(int layer);
    std::array<int, oppressor::layerCount> getOrder() const noexcept;
    bool moveLayer(int id, int targetSlot);
    void restoreFactory();
    float activity(int id) const { return engine.activity(id); }
    float inputLevel() const { return inputMeter.load(); }
    float outputLevel() const { return outputMeter.load(); }
    bool hasNumericalFault() const { return engine.numericalFault(); }
    oppressor::AttunementReading attunementReading() const noexcept { return attunement.reading(); }
    juce::AudioProcessorValueTreeState state;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static uint64_t pack(const std::array<int, oppressor::layerCount>&) noexcept;
    static bool unpack(uint64_t, std::array<int, oppressor::layerCount>&) noexcept;
    oppressor::Settings snapshot() const;
    std::array<std::array<std::atomic<float>*, oppressor::controlsPerLayer>, oppressor::layerCount> values {};
    std::array<std::atomic<float>*, oppressor::layerCount> enables {};
    std::array<std::atomic<float>*, 9> globals {};
    std::atomic<float> *meltdown = nullptr, *sync = nullptr, *division = nullptr;
    std::atomic<uint64_t> routing { 0 };
    uint64_t activeRoute = 0;
    juce::SmoothedValue<float> routeGain;
    juce::dsp::Oversampling<float> oversampling { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::AudioBuffer<float> stereo;
    oppressor::DspEngine engine;
    oppressor::Attunement attunement;
    std::atomic<float> inputMeter { 0 }, outputMeter { 0 };
    int maximumBlock = 512;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OppressorProcessor)
};

inline constexpr const char* globalIds[] { "input", "output", "wet", "furnace_macro", "hammer_macro",
                                         "gears_macro", "pressure", "organics", "death" };
