#pragma once
#include "PluginProcessor.h"
#include "IndustrialLook.h"

// A fixed 128x128 logical-pixel CRT emote is repainted from an atomic analysis snapshot.
class AttunementWindow final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit AttunementWindow(OppressorProcessor&);
    void paint(juce::Graphics&) override;
    int refreshIntervalMs() const noexcept { return getTimerInterval(); }
    static void drawEmote(juce::Graphics&, const oppressor::AttunementReading&, const MillPalette&);
private:
    void timerCallback() override;
    OppressorProcessor& processor;
    oppressor::AttunementReading displayed;
};
