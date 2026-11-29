#pragma once
#include "PluginProcessor.h"
#include "IndustrialLook.h"
#include "AttunementView.h"
#include <memory>

// Each reusable dial binds directly to a host parameter and owns its random relic appearance.
class RelicDial final : public juce::Component
{
public:
    RelicDial(OppressorProcessor&, const juce::String& id, const juce::String& caption, bool organ = false);
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String caption;
    bool isOrgan;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class LayerCard;
class LayerGrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LayerGrip(OppressorProcessor&, int);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
private:
    OppressorProcessor& processor; int id;
};

// Only the high-contrast grip initiates dragging; knob gestures cannot accidentally reorder layers.
class LayerCard final : public juce::Component, public juce::DragAndDropTarget
{
public:
    LayerCard(OppressorProcessor&, int, std::function<void()>);
    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragEnter(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;
    int slot = 0;
    bool expanded = true;
private:
    OppressorProcessor& processor;
    int id;
    bool hover = false;
    LayerGrip grip;
    juce::ToggleButton enabled { "ACTIVE" };
    juce::TextButton expand { "FOLD" };
    std::array<std::unique_ptr<RelicDial>, 5> dials;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttachment;
    std::function<void()> relayout;
};

// The skull is a dedicated animated window inside the editor; it never opens an unowned OS window.
class DeathWindow final : public juce::Component
{
public:
    explicit DeathWindow(OppressorProcessor& p) : processor(p) {}
    void paint(juce::Graphics&) override;
private:
    OppressorProcessor& processor;
};

class OppressorEditor final : public juce::AudioProcessorEditor, private juce::Timer,
                             public juce::DragAndDropContainer
{
public:
    explicit OppressorEditor(OppressorProcessor&);
    ~OppressorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void arrangeLayers();
    OppressorProcessor& processor;
    IndustrialLook look;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Viewport viewport;
    juce::Component rack;
    std::array<std::unique_ptr<LayerCard>, oppressor::layerCount> cards;
    std::array<std::unique_ptr<RelicDial>, 9> globals;
    juce::TextButton meltdown { "MELTDOWN" }, lock { "LAYERS LOCKED" }, reset { "RESET MILL" };
    juce::ToggleButton sync { "HOST SYNC" };
    juce::ComboBox division;
    DeathWindow death;
    AttunementWindow attunement;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> meltdownAttachment, lockAttachment, syncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divisionAttachment;
    std::array<int, oppressor::layerCount> displayedOrder {};
    bool lastMeltdown = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OppressorEditor)
};
