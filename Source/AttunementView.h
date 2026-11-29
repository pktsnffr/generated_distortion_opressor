#pragma once
#include "PluginProcessor.h"
#include "IndustrialLook.h"

// A fixed 128x128 logical-pixel CRT emote is repainted from an atomic analysis snapshot.
class AttunementWindow final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit AttunementWindow(OppressorProcessor&);
    void paint(juce::Graphics&) override;
    static void drawEmote(juce::Graphics&, const oppressor::AttunementReading&, const MillPalette&);
private:
    OppressorProcessor& processor;
};
