#include "IndustrialLook.h"
#include <BinaryData.h>
#include "LayerSpecs.h"

MillPalette MillPalette::get(bool meltdown)
{
    if (meltdown) return { juce::Colour(0xff101110), juce::Colour(0xff20221f), juce::Colour(0xffdedfd9),
        juce::Colour(0xff92998b), juce::Colour(0xffff0000), juce::Colour(0xffbeef00) };
    return { juce::Colour(0xff101113), juce::Colour(0xff1b1d20), juce::Colour(0xffe7dac3),
        juce::Colour(0xff9b968b), juce::Colour(0xffe9863c), juce::Colour(0xffb7c581) };
}
IndustrialLook::IndustrialLook()
{
    blackletter = juce::Typeface::createSystemTypefaceFor(BinaryData::UnifrakturCookBold_ttf, BinaryData::UnifrakturCookBold_ttfSize);
    setMeltdown(false);
}
void IndustrialLook::setMeltdown(bool active)
{
    meltdown = active; const auto p = palette();
    setColour(juce::Slider::textBoxTextColourId, p.text);
    setColour(juce::Slider::textBoxBackgroundColourId, p.coal);
    setColour(juce::Slider::textBoxOutlineColourId, p.muted.withAlpha(0.3f));
    setColour(juce::Slider::textBoxHighlightColourId, p.fire.withAlpha(0.5f));
    setColour(juce::Label::textColourId, p.text);
    setColour(juce::ComboBox::backgroundColourId, p.panel);
    setColour(juce::ComboBox::textColourId, p.text);
    setColour(juce::ComboBox::outlineColourId, p.muted);
    setColour(juce::PopupMenu::backgroundColourId, p.coal);
    setColour(juce::PopupMenu::textColourId, p.text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, p.fire.darker());
    setColour(juce::TextButton::textColourOffId, p.text);
    setColour(juce::TextButton::textColourOnId, p.coal);
    setColour(juce::ScrollBar::thumbColourId, p.fire.withAlpha(0.6f));
}
juce::Font IndustrialLook::gothic(float height) const { return juce::Font(juce::FontOptions(blackletter).withHeight(height)); }
juce::Font IndustrialLook::getLabelFont(juce::Label&) { return juce::Font(juce::FontOptions(12)); }
juce::Font IndustrialLook::getTextButtonFont(juce::TextButton&, int) { return juce::Font(juce::FontOptions(12).withStyle("Bold")); }

// A conventional circular knob carries a small central relic; its independent pointer always shows value.
void IndustrialLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                      float value, float start, float end, juce::Slider& slider)
{
    const bool organ = bool(slider.getProperties()["organ"]);
    const auto p = palette();
    auto area = juce::Rectangle<float>(float(x), float(y), float(w), float(h)).reduced(7);
    const float diameter = std::min(area.getWidth(), area.getHeight());
    area = area.withSizeKeepingCentre(diameter, diameter);
    const auto centre = area.getCentre(); const float r = diameter * 0.5f;
    const auto angle = start + value * (end - start);
    const auto accent = organ ? juce::Colour(0xffe8a091) : p.fire;
    juce::Path track, arc;
    track.addCentredArc(centre.x, centre.y, r, r, 0, start, end, true);
    arc.addCentredArc(centre.x, centre.y, r, r, 0, start, angle, true);
    g.setColour(organ ? juce::Colour(0xff44262e) : p.muted.withAlpha(0.25f)); g.strokePath(track, juce::PathStrokeType(2));
    g.setColour(accent); g.strokePath(arc, juce::PathStrokeType(3));
    g.setColour(juce::Colours::black.withAlpha(0.6f)); g.fillEllipse(area.reduced(4).translated(1, 4));
    const auto rim = area.reduced(4);
    const auto light = organ ? juce::Colour(0xff754052) : p.muted.darker(0.25f);
    const auto dark = organ ? juce::Colour(0xff301823) : p.coal;
    g.setGradientFill(juce::ColourGradient(light, rim.getTopLeft(), dark, rim.getBottomRight(), false));
    g.fillEllipse(rim);
    g.setColour(organ ? juce::Colour(0xffa96878) : p.muted); g.drawEllipse(rim, 1);
    g.setGradientFill(juce::ColourGradient(dark.brighter(0.2f), centre.x, centre.y - r * 0.6f, dark, centre.x, centre.y + r, false));
    g.fillEllipse(area.reduced(7));
    g.setColour(light.withAlpha(0.65f));
    for (int i = 0; i < 24; ++i)
    {
        const auto a = float(i * 2 * oppressor::pi / 24);
        g.drawLine({ centre.getPointOnCircumference(r * 0.78f, a), centre.getPointOnCircumference(r * 0.82f, a) }, 1);
    }
    if (organ)
    {
        // The organ's fixed flesh, vessels and pointer ignore every global theme modification.
        const auto flesh = area.withSizeKeepingCentre(diameter * 0.54f, diameter * 0.54f);
        juce::Path heart;
        heart.startNewSubPath(0, -0.50f); heart.cubicTo(-0.95f, -1.3f, -1.2f, 0.4f, -0.10f, 0.95f);
        heart.cubicTo(0.95f, 0.65f, 1.10f, -0.95f, 0.45f, -0.75f); heart.quadraticTo(0.10f, -0.85f, 0, -0.50f);
        heart.closeSubPath(); heart.applyTransform(heart.getTransformToScaleToFit(flesh, false));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffdb8c80), flesh.getTopLeft(), juce::Colour(0xff611d38), flesh.getBottomRight(), false));
        g.fillPath(heart); g.setColour(juce::Colour(0xfff2b5a2)); g.strokePath(heart, juce::PathStrokeType(1));
        g.setColour(juce::Colour(0xff69274e));
        for (int i = 0; i < 4; ++i)
        {
            juce::Path vein; const auto vx = centre.x - r * 0.18f + float(i) * r * 0.12f;
            vein.startNewSubPath(vx, centre.y - r * 0.25f); vein.quadraticTo(vx - r * 0.13f, centre.y, centre.x, centre.y + r * 0.25f);
            g.strokePath(vein, juce::PathStrokeType(1));
        }
    }
    else
    {
        const int style = int(slider.getProperties()["relic"]);
        const auto rust = meltdown ? p.muted.darker() : juce::Colour(0xff86492d);
        juce::Path object;
        if (style == 0) // Bent rusty nail and a battered square head.
        {
            object.startNewSubPath(-0.12f, -0.65f); object.lineTo(0.17f, -0.65f); object.lineTo(0.11f, 0.20f);
            object.lineTo(0.38f, 0.70f); object.lineTo(0.09f, 0.45f); object.lineTo(-0.13f, 0.1f); object.closeSubPath();
            object.addRoundedRectangle(-0.43f, -0.75f, 0.86f, 0.28f, 0.06f);
        }
        else if (style == 1) // Gear teeth rotate with the parameter.
        {
            for (int i = 0; i < 48; ++i)
            {
                const auto a = float(i) * float(2 * oppressor::pi / 48);
                const auto radius = i % 4 < 2 ? 0.78f : 0.59f;
                const auto point = juce::Point<float>(std::sin(a) * radius, std::cos(a) * radius);
                if (i == 0) object.startNewSubPath(point); else object.lineTo(point);
            }
            object.closeSubPath();
        }
        else if (style == 2) // An elbow pipe and two bolted collars.
        {
            object.startNewSubPath(-0.60f, 0.45f); object.lineTo(0.33f, 0.45f); object.lineTo(0.33f, -0.65f);
            object.lineTo(-0.05f, -0.65f); object.lineTo(-0.05f, 0.02f); object.lineTo(-0.60f, 0.02f); object.closeSubPath();
            object.addRectangle(-0.68f, -0.06f, 0.17f, 0.60f); object.addRectangle(-0.14f, -0.70f, 0.55f, 0.18f);
        }
        else // Jagged translucent glass shard.
        {
            object.startNewSubPath(-0.55f, 0.65f); object.lineTo(-0.35f, -0.42f); object.lineTo(0.20f, -0.84f);
            object.lineTo(0.12f, -0.10f); object.lineTo(0.65f, -0.35f); object.lineTo(0.29f, 0.71f); object.closeSubPath();
        }
        object.applyTransform(juce::AffineTransform::scale(r * 0.55f).translated(centre.x, centre.y));
        g.setGradientFill(juce::ColourGradient(style == 3 ? p.acid.withAlpha(0.55f) : rust.brighter(0.35f), area.getTopLeft(), p.coal, area.getBottomRight(), false));
        g.fillPath(object); g.setColour(style == 3 ? p.text.withAlpha(0.8f) : rust.brighter(0.8f));
        g.strokePath(object, juce::PathStrokeType(1));
        if (style == 1) { g.setColour(p.coal); g.fillEllipse(centre.x - r * 0.10f, centre.y - r * 0.10f, r * 0.20f, r * 0.20f); }
    }
    const auto tip = centre.getPointOnCircumference(r * 0.81f, angle);
    const auto base = centre.getPointOnCircumference(r * 0.58f, angle);
    g.setColour(organ ? juce::Colour(0xffffd2b9) : p.acid); g.drawLine({ base, tip }, 3);
}

void IndustrialLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down)
{
    const auto p = palette(); const bool active = b.getToggleState();
    g.setColour(active ? p.fire : (hover || down ? p.panel.brighter(0.2f) : p.panel));
    g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(1), 3);
    g.setColour(active ? p.fire : p.muted.withAlpha(0.5f));
    g.drawRoundedRectangle(b.getLocalBounds().toFloat().reduced(1), 3, 1);
}
void IndustrialLook::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const auto p = palette(); const auto box = juce::Rectangle<float>(3, float(b.getHeight()) * 0.5f - 6, 12, 12);
    g.setColour(b.getToggleState() ? p.acid : p.muted.darker()); g.fillRect(box);
    g.setColour(p.text); g.setFont(juce::FontOptions(12));
    g.drawText(b.getButtonText(), b.getLocalBounds().withTrimmedLeft(22), juce::Justification::centredLeft);
}

// A deterministic procedural steel mill needs no external image service or GPU texture allocation.
void IndustrialLook::drawSteelMill(juce::Graphics& g, juce::Rectangle<int> bounds, bool meltdown, double time)
{
    const auto p = MillPalette::get(meltdown); const auto r = bounds.toFloat();
    g.setGradientFill(juce::ColourGradient(p.coal, r.getTopLeft(), p.fire.darker(0.9f), r.getBottomRight(), false)); g.fillRect(r);
    g.setGradientFill(juce::ColourGradient(p.fire.withAlpha(0.14f), r.getCentreX(), r.getHeight() * 0.65f, juce::Colours::transparentBlack, r.getWidth() * 0.15f, 0, true)); g.fillRect(r);
    // Furnace mouths, riveted pipes and drifting smoke sit behind the glass control surface.
    for (int i = 0; i < 5; ++i)
    {
        const float fx = r.getWidth() * (0.05f + float(i) * 0.23f);
        const float fy = r.getHeight() * 0.33f;
        g.setColour(p.coal.withAlpha(0.6f)); g.fillRoundedRectangle(fx, fy, 140, 220, 50);
        g.setGradientFill(juce::ColourGradient(p.fire.withAlpha(0.27f), fx + 70, fy + 170,
            p.coal.withAlpha(0.5f), fx + 70, fy + 10, false));
        g.fillRoundedRectangle(fx + 12, fy + 20, 116, 185, 45);
        g.setColour(p.muted.withAlpha(0.15f)); g.drawRoundedRectangle(fx - 4, fy - 4, 148, 228, 52, 6);
        g.drawLine(fx + 144, fy + 35, fx + 210, fy + 35, 14);
        for (int bolt = 0; bolt < 6; ++bolt) g.fillEllipse(fx - 3, fy + 45 + float(bolt) * 28, 4, 4);
        g.setColour((meltdown ? p.muted : p.coal).withAlpha(0.12f));
        for (int cloud = 0; cloud < 4; ++cloud)
        {
            const auto drift = float(std::sin(time * 0.1 + i + cloud)) * 25;
            g.fillEllipse(fx - 40 + drift, fy - 60 - float(cloud) * 44, 200 + float(cloud) * 20, 90);
        }
    }
    g.setColour(p.coal.withAlpha(0.8f));
    for (int i = 0; i < 9; ++i)
    {
        const auto x = r.getWidth() * float(i) / 8;
        g.fillRect(x, 80.0f, 20.0f, r.getHeight());
        g.fillRect(x - 12, 115.0f + float(i % 3) * 50, 48.0f, r.getHeight() * 0.45f);
    }
    juce::Random grain(0x5ee17);
    for (int i = 0; i < 180; ++i)
    {
        const auto x = grain.nextFloat() * r.getWidth(), y = grain.nextFloat() * r.getHeight();
        g.setColour((i % 3 ? p.muted : p.fire).withAlpha(0.035f + grain.nextFloat() * 0.06f));
        g.fillRect(x, y, grain.nextFloat() * 65 + 2, 1.0f);
    }
    for (int i = 0; i < 16; ++i)
    {
        const auto x = float(std::fmod(i * 193.7 + std::sin(time + i) * 15, r.getWidth()));
        const auto y = float(r.getHeight() - std::fmod(time * (12 + i) + i * 67, r.getHeight()));
        g.setColour((meltdown && i % 2 ? p.acid : p.fire).withAlpha(0.4f)); g.fillEllipse(x, y, 2, 3);
    }
}
