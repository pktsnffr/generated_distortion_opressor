#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Theme colours are exact in Meltdown; flesh is drawn with a separate immutable palette.
struct MillPalette
{
    juce::Colour coal, panel, text, muted, fire, acid;
    static MillPalette get(bool meltdown);
};
class IndustrialLook final : public juce::LookAndFeel_V4
{
public:
    IndustrialLook();
    void setMeltdown(bool);
    bool isMeltdown() const { return meltdown; }
    MillPalette palette() const { return MillPalette::get(meltdown); }
    juce::Font gothic(float height) const;
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    juce::Font getLabelFont(juce::Label&) override;
    static void drawSteelMill(juce::Graphics&, juce::Rectangle<int>, bool, double);
private:
    bool meltdown = false;
    juce::Typeface::Ptr blackletter;
};
