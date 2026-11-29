#include "PluginEditor.h"

namespace
{
IndustrialLook& style(juce::Component& c) { return static_cast<IndustrialLook&>(c.getLookAndFeel()); }
float read(OppressorProcessor& p, const char* id) { return p.state.getRawParameterValue(id)->load(); }
juce::String decibels(float v)
{ return v > 0.00001f && std::isfinite(v) ? juce::String(20 * std::log10(v), 1) + " dB" : "-inf dB"; }
}

RelicDial::RelicDial(OppressorProcessor& p, const juce::String& id, const juce::String& name, bool organ)
    : caption(name), isOrgan(organ)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 18);
    slider.setRotaryParameters(float(oppressor::pi * 1.25), float(oppressor::pi * 2.75), true);
    slider.setScrollWheelEnabled(false);
    slider.getProperties().set("relic", juce::Random::getSystemRandom().nextInt(4));
    slider.getProperties().set("organ", organ);
    if (auto* parameter = p.state.getParameter(id))
    {
        slider.setDoubleClickReturnValue(true, parameter->convertFrom0to1(parameter->getDefaultValue()));
        slider.setTooltip(parameter->getName(100) + ": drag to adjust; Shift-drag for precision; double-click resets; click value to type.");
    }
    if (organ)
    {
        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff0b7aa));
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff28151d));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff713346));
        slider.setColour(juce::Slider::textBoxHighlightColourId, juce::Colour(0xff713346));
    }
    addAndMakeVisible(slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, id, slider);
    // Install formatting after attachment creation, which supplies its own default formatter.
    if (auto* parameter = p.state.getParameter(id))
    {
        slider.textFromValueFunction = [parameter](double v)
        {
            const auto value = (float) v;
            return juce::String(value, std::abs(value) < 10 ? 2 : (std::abs(value) < 100 ? 1 : 0)) + " " + parameter->getLabel();
        };
        slider.valueFromTextFunction = [](const juce::String& t) { return t.getDoubleValue(); };
        slider.updateText();
    }
}
void RelicDial::resized() { slider.setBounds(getLocalBounds().withTrimmedTop(25).reduced(1, 0)); }
void RelicDial::paint(juce::Graphics& g)
{
    if (isOrgan)
    {
        // An opaque flesh pod keeps even the organ's surrounding surface independent of Meltdown.
        g.setColour(juce::Colour(0xff28151d)); g.fillRect(getLocalBounds());
        g.setColour(juce::Colour(0xff713346)); g.drawRect(getLocalBounds(), 1);
    }
    g.setColour(isOrgan ? juce::Colour(0xffe8a091) : style(*this).palette().text);
    g.setFont(style(*this).gothic(20)); g.drawText(caption, getLocalBounds().removeFromTop(25), juce::Justification::centred);
}

LayerGrip::LayerGrip(OppressorProcessor& p, int layer) : processor(p), id(layer)
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setTooltip("HATCHED GRIP: unlock layers, then drag this grip onto a layer to move its position in the audio pipeline.");
}
void LayerGrip::paint(juce::Graphics& g)
{
    const auto p = style(*this).palette(); const auto r = getLocalBounds();
    g.setColour(p.acid); g.fillRect(r);
    g.saveState(); g.reduceClipRegion(r); g.setColour(p.coal);
    for (int x = -r.getHeight(); x < r.getWidth() + r.getHeight(); x += 9)
        g.drawLine(float(x), 0, float(x + r.getHeight()), float(r.getHeight()), 4);
    g.restoreState();
    if (read(processor, "lock") > 0.5f)
    {
        g.setColour(p.coal); g.fillRoundedRectangle(7, 8, 16, 21, 2);
        g.setColour(p.text); g.drawRect(11, 17, 8, 8); g.drawRoundedRectangle(12, 12, 6, 8, 3, 1.5f);
    }
}
void LayerGrip::mouseDown(const juce::MouseEvent&) {}
void LayerGrip::mouseDrag(const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 5 || read(processor, "lock") > 0.5f) return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
        if (!container->isDragAndDropActive()) container->startDragging("layer:" + juce::String(id), this);
}

// Cards expose every layer control and a dedicated bypass, with no audio processing on the UI thread.
LayerCard::LayerCard(OppressorProcessor& p, int layer, std::function<void()> refresh)
    : processor(p), id(layer), grip(p, layer), relayout(std::move(refresh))
{
    addAndMakeVisible(grip); addAndMakeVisible(enabled); addAndMakeVisible(expand);
    enableAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, OppressorProcessor::enableParam(id), enabled);
    enabled.setTooltip("Bypass this layer without moving it or erasing its controls.");
    expand.setTooltip("Fold or expand this control panel; audio processing is unaffected.");
    expand.onClick = [this] { expanded = !expanded; expand.setButtonText(expanded ? "FOLD" : "OPEN"); relayout(); };
    for (int i = 0; i < 5; ++i)
    {
        dials[(size_t) i] = std::make_unique<RelicDial>(processor, OppressorProcessor::layerParam(id, i), oppressor::layers[(size_t) id].controls[(size_t) i].name);
        addAndMakeVisible(*dials[(size_t) i]);
    }
}
void LayerCard::paint(juce::Graphics& g)
{
    const auto p = style(*this).palette(); const auto r = getLocalBounds().toFloat();
    g.setColour(p.panel.withAlpha(0.97f)); g.fillRoundedRectangle(r.reduced(1), 5);
    g.setColour(hover ? p.acid : p.muted.withAlpha(0.25f)); g.drawRoundedRectangle(r.reduced(1), 5, hover ? 2.0f : 1.0f);
    g.setColour(p.fire); g.setFont(juce::FontOptions(11).withStyle("Bold"));
    g.drawText(juce::String(slot + 1).paddedLeft('0', 2), 45, 10, 26, 20, juce::Justification::centred);
    g.setColour(p.text); g.setFont(style(*this).gothic(27));
    g.drawText(oppressor::layers[(size_t) id].name, 78, 5, getWidth() - 268, 34, juce::Justification::centredLeft);
    g.setColour(p.muted); g.setFont(juce::FontOptions(11));
    g.drawFittedText(oppressor::layers[(size_t) id].description, 45, 41, getWidth() - 60, 23, juce::Justification::centredLeft, 1);
    const auto level = std::clamp(processor.activity(id), 0.0f, 1.0f);
    g.setColour(p.coal); g.fillRect(45.0f, 36.0f, float(getWidth() - 60), 2.0f);
    g.setColour(p.acid.withAlpha(0.8f)); g.fillRect(45.0f, 36.0f, float(getWidth() - 60) * std::sqrt(level), 2.0f);
}
void LayerCard::resized()
{
    grip.setBounds(9, 10, 29, 39);
    enabled.setBounds(getWidth() - 172, 9, 91, 25); expand.setBounds(getWidth() - 76, 9, 65, 25);
    const int width = (getWidth() - 46) / 5;
    for (int i = 0; i < 5; ++i)
    {
        dials[(size_t) i]->setVisible(expanded);
        dials[(size_t) i]->setBounds(25 + width * i, 67, width, 119);
    }
}
bool LayerCard::isInterestedInDragSource(const SourceDetails& d)
{ return d.description.toString().startsWith("layer:") && read(processor, "lock") < 0.5f; }
void LayerCard::itemDragEnter(const SourceDetails&) { hover = true; repaint(); }
void LayerCard::itemDragExit(const SourceDetails&) { hover = false; repaint(); }
void LayerCard::itemDropped(const SourceDetails& d)
{
    hover = false;
    if (isInterestedInDragSource(d)) processor.moveLayer(d.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue(), slot);
    relayout();
}

// Death's jaw, eye sockets, drips and rising sludge respond to the same macro that crushes audio.
void DeathWindow::paint(juce::Graphics& g)
{
    const auto p = style(*this).palette(); const auto r = getLocalBounds().toFloat().reduced(2);
    const float death = read(processor, "death") * 0.01f;
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    g.setColour(p.coal); g.fillRoundedRectangle(r, 4);
    g.saveState(); g.reduceClipRegion(r.toNearestInt());
    g.setColour(p.fire.withAlpha(0.06f + death * 0.15f));
    for (int y = 0; y < getHeight(); y += 4) g.drawHorizontalLine(y, 0, float(getWidth()));
    const auto cx = r.getCentreX() + std::sin(float(t * 31)) * death * 2;
    const auto cy = r.getCentreY() - 6 + death * 13;
    const auto skull = juce::Rectangle<float>(cx - 35, cy - 43, 70, 66 - death * 8);
    const auto bone = p.text.interpolatedWith(p.acid, death * 0.8f);
    g.setColour(bone); g.fillEllipse(skull); g.fillRoundedRectangle(cx - 23, cy - 3, 46, 27 + death * 7, 8);
    const auto jaw = 6 + death * (12 + 4 * std::sin(float(t * 17)));
    g.setColour(p.coal);
    g.fillEllipse(cx - 25, cy - 22, 19, 19 + death * 8); g.fillEllipse(cx + 6, cy - 22, 19, 19 + death * 8);
    juce::Path nose; nose.addTriangle(cx, cy - 8, cx - 5, cy + 3, cx + 5, cy + 3); g.fillPath(nose);
    g.fillEllipse(cx - 13, cy + 8, 26, jaw);
    g.setColour(p.fire); g.fillEllipse(cx - 18, cy - 17, 4, 6); g.fillEllipse(cx + 13, cy - 17, 4, 6);
    g.setColour(bone);
    for (int i = 0; i < 5; ++i) g.fillRect(cx - 13 + float(i) * 5.5f, cy + 8, 3.0f, 4.0f);
    // Sludge remains green in both themes, using the specified Meltdown acid when active.
    const auto green = style(*this).isMeltdown() ? juce::Colour(0xffbeef00) : juce::Colour(0xff83ae32);
    g.setColour(green.withAlpha(0.9f));
    for (int i = 0; i < 6; ++i)
    {
        const auto x = cx - 27 + float(i) * 11;
        const auto length = death * (8 + 25 * float(0.5 + 0.5 * std::sin(t * 2 + i * 4)));
        g.fillRoundedRectangle(x, cy + 18, 5, std::max(1.0f, length), 2.5f);
    }
    juce::Path goo; const auto surface = r.getBottom() - 9 - death * 25;
    goo.startNewSubPath(r.getX(), r.getBottom()); goo.lineTo(r.getX(), surface);
    for (int x = 0; x <= getWidth(); x += 4)
        goo.lineTo(float(x), surface + 3 * std::sin(float(x) * 0.08f + float(t * 2.4)));
    goo.lineTo(r.getRight(), r.getBottom()); goo.closeSubPath(); g.fillPath(goo);
    g.restoreState(); g.setColour(p.muted); g.drawRoundedRectangle(r, 4, 1);
    g.setColour(p.acid); g.setFont(juce::FontOptions(9).withStyle("Bold"));
    g.drawText(death > 0.7f ? "DEATH / STRUCTURAL COLLAPSE" : "DEATH / BIOHAZARD MONITOR", 7, 5, getWidth() - 14, 14, juce::Justification::centred);
}

// The editor is a resizable control room: global machinery above a scrollable, reorderable rack.
OppressorEditor::OppressorEditor(OppressorProcessor& p) : AudioProcessorEditor(p), processor(p), death(p), attunement(p)
{
    setLookAndFeel(&look);
    const char* captions[] { "Input", "Output", "Wet", "Furnace", "Hammer", "Gears", "Pressure", "Organics", "Death" };
    for (int i = 0; i < 9; ++i)
    {
        globals[(size_t) i] = std::make_unique<RelicDial>(processor, globalIds[i], captions[i], i == 7);
        addAndMakeVisible(*globals[(size_t) i]);
    }
    addAndMakeVisible(death); addAndMakeVisible(attunement); addAndMakeVisible(meltdown); addAndMakeVisible(lock); addAndMakeVisible(reset);
    addAndMakeVisible(sync); addAndMakeVisible(division); addAndMakeVisible(viewport);
    meltdown.setClickingTogglesState(true); lock.setClickingTogglesState(true);
    meltdown.setTooltip("DANGER: removes output limiting and feedback-energy caps. Extreme levels and runaway feedback are possible. Lower monitoring volume first.");
    lock.setTooltip("Lock or unlock only the physical order of the 14 processing layers.");
    reset.setTooltip("Restore all factory parameters and the original signal order.");
    reset.onClick = [this] { processor.restoreFactory(); arrangeLayers(); };
    meltdownAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "meltdown", meltdown);
    lockAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "lock", lock);
    syncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "sync", sync);
    division.addItemList({ "1/32", "1/16", "1/8", "1/4", "1/4 dotted", "1/2", "1/2 dotted", "1 bar" }, 1);
    division.setTooltip("Reservoir delay division; uses host tempo when sync is enabled, otherwise Time controls milliseconds.");
    divisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "division", division);
    viewport.setViewedComponent(&rack, false); viewport.setScrollBarsShown(true, false); viewport.setScrollBarThickness(9);
    for (int i = 0; i < oppressor::layerCount; ++i)
    {
        cards[(size_t) i] = std::make_unique<LayerCard>(processor, i, [this] { arrangeLayers(); });
        rack.addAndMakeVisible(*cards[(size_t) i]);
    }
    lastMeltdown = read(processor, "meltdown") > 0.5f; look.setMeltdown(lastMeltdown);
    setResizable(true, true); setResizeLimits(1120, 760, 1800, 1500); setSize(1320, 1028);
    startTimerHz(24);
}
OppressorEditor::~OppressorEditor() { stopTimer(); setLookAndFeel(nullptr); }
void OppressorEditor::resized()
{
    const int skullWidth = 210, margin = 24;
    const int dialWidth = (getWidth() - margin * 2 - skullWidth - 18) / 9;
    attunement.setBounds(20, 14, 128, 128);
    for (int i = 0; i < 9; ++i) globals[(size_t) i]->setBounds(margin + i * dialWidth, 163, dialWidth, 143);
    death.setBounds(getWidth() - margin - skullWidth, 166, skullWidth, 140);
    meltdown.setBounds(24, 323, 140, 32); lock.setBounds(176, 323, 167, 32);
    sync.setBounds(366, 323, 114, 32); division.setBounds(485, 324, 128, 30);
    reset.setBounds(getWidth() - 150, 323, 126, 32);
    viewport.setBounds(22, 450, getWidth() - 44, getHeight() - 478);
    arrangeLayers();
}
void OppressorEditor::arrangeLayers()
{
    displayedOrder = processor.getOrder();
    const auto width = viewport.getWidth() - 12; const auto cardWidth = (width - 14) / 2;
    int y = 0;
    for (int row = 0; row < 7; ++row)
    {
        int height = 0;
        for (int column = 0; column < 2; ++column)
        {
            const auto slot = row * 2 + column; const auto id = displayedOrder[(size_t) slot];
            auto& card = *cards[(size_t) id]; card.slot = slot;
            const auto h = card.expanded ? 197 : 71;
            card.setBounds(column * (cardWidth + 14), y, cardWidth, h); card.resized(); height = std::max(height, h);
        }
        y += height + 13;
    }
    rack.setSize(width, y); repaint();
}

// Activity is read from atomic meters; repainting never contends with the audio callback.
void OppressorEditor::timerCallback()
{
    const bool active = read(processor, "meltdown") > 0.5f;
    if (active != lastMeltdown)
    {
        lastMeltdown = active; look.setMeltdown(active); sendLookAndFeelChange();
    }
    lock.setButtonText(read(processor, "lock") > 0.5f ? "LAYERS LOCKED" : "LAYERS UNLOCKED");
    if (isDragAndDropActive())
    {
        const auto point = viewport.getLocalPoint(nullptr, juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().toInt());
        viewport.autoScroll(point.x, point.y, 35, 18);
    }
    if (displayedOrder != processor.getOrder()) arrangeLayers();
    repaint(); rack.repaint(); death.repaint(); attunement.repaint();
}
void OppressorEditor::paint(juce::Graphics& g)
{
    const auto p = look.palette(); const auto time = juce::Time::getMillisecondCounterHiRes() * 0.001;
    IndustrialLook::drawSteelMill(g, getLocalBounds(), lastMeltdown, time);
    g.setColour(p.coal.withAlpha(0.68f)); g.fillRect(0, 0, getWidth(), 156);
    g.setColour(p.fire); g.fillRect(166, 23, 4, 89);
    g.setFont(look.gothic(getWidth() < 1240 ? 44.0f : 53.0f)); g.setColour(p.text);
    g.drawText("Distortion Oppressor", 182, 20, getWidth() - 555, 65, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(11).withStyle("Bold")); g.setColour(p.muted);
    g.drawFittedText("XIV ENGINES / INDUSTRIAL DECAY / ORGANIC CATASTROPHE", 184, 90, getWidth() - 570, 18, juce::Justification::centredLeft, 1);
    g.setFont(juce::FontOptions(10));
    g.drawText("ATTUNEMENT / 32 MIDI-DRIVEN STATES / MODE ESTIMATE + MELODIC CONTOUR", 184, 117, getWidth() - 210, 18, juce::Justification::centredLeft);
    g.setColour(lastMeltdown ? p.fire : p.acid); g.setFont(juce::FontOptions(12).withStyle("Bold"));
    g.drawText(lastMeltdown ? "MELTDOWN / NO ENERGY LIMITS" : "CONTAINMENT ACTIVE / 2x OVERSAMPLING", getWidth() - 360, 24, 332, 22, juce::Justification::centredRight);
    g.setColour(p.text); g.setFont(juce::FontOptions(12));
    g.drawText("IN " + decibels(processor.inputLevel()) + "    OUT " + decibels(processor.outputLevel()), getWidth() - 320, 51, 292, 20, juce::Justification::centredRight);
    g.setColour(lastMeltdown ? p.fire : p.muted); g.setFont(juce::FontOptions(11));
    g.drawText(lastMeltdown ? "WARNING: RUNAWAY FEEDBACK / EXTREME OUTPUT — LOWER MONITORS" : "The mill is hungry. Feed it sound.  |  Death crushes the clock and poisons the echoes.",
        25, 363, getWidth() - 50, 18, juce::Justification::centredLeft);
    // Fourteen route cells and animated moving dots reveal processing order and signal energy.
    const float cell = float(getWidth() - 48) / 14;
    g.setFont(juce::FontOptions(9).withStyle("Bold"));
    for (int slot = 0; slot < 14; ++slot)
    {
        const int id = displayedOrder[(size_t) slot]; const float x = 24 + cell * float(slot);
        const auto activity = std::clamp(processor.activity(id), 0.0f, 1.0f);
        const bool enabled = processor.state.getRawParameterValue(OppressorProcessor::enableParam(id))->load() > 0.5f;
        g.setColour(p.panel); g.fillRoundedRectangle(x, 394, cell - 9, 38, 2);
        g.setColour(enabled ? p.acid.withAlpha(0.3f + activity * 0.7f) : p.muted.withAlpha(0.3f));
        g.drawRoundedRectangle(x, 394, cell - 9, 38, 2, 1);
        g.drawText(juce::String(slot + 1).paddedLeft('0', 2) + (enabled ? " >" : " /"), int(x), 397, int(cell) - 9, 13, juce::Justification::centred);
        g.setColour(enabled ? p.text : p.muted);
        g.drawFittedText(oppressor::layers[(size_t) id].name, int(x) + 2, 413, int(cell) - 13, 14, juce::Justification::centred, 1, 0.65f);
        g.setColour(p.fire);
        const auto motion = float(std::fmod(time * 0.9, 1.0));
        if (activity > 0.001f && enabled) g.fillEllipse(x + motion * (cell - 13), 435, 4, 4);
    }
    g.setColour(p.coal); g.fillRect(0, getHeight() - 24, getWidth(), 24);
    g.setFont(juce::FontOptions(10)); g.setColour(p.muted);
    g.drawText("GRIP TO REORDER  /  SHIFT + DRAG: FINE  /  DOUBLE-CLICK: DEFAULT  /  CLICK VALUE: TYPE", 24, getHeight() - 23, getWidth() - 200, 21, juce::Justification::centredLeft);
    g.setColour(processor.hasNumericalFault() ? p.fire : p.acid);
    g.drawText(processor.hasNumericalFault() ? "NON-FINITE REPAIRED" : "DO / 0.1.0", getWidth() - 180, getHeight() - 23, 156, 21, juce::Justification::centredRight);
}
