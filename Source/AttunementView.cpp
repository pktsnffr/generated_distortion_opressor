#include "AttunementView.h"

AttunementWindow::AttunementWindow(OppressorProcessor& p) : processor(p)
{
    setName("Attunement"); setComponentID("attunement");
    displayed = processor.attunementReading();
    startTimerHz(oppressor::Attunement::updateRateHz);
    setTooltip("ATTUNEMENT: 32 MIDI-reactive emotions. Estimated tonal mode + held / flowing / angular / fractured contour. Route MIDI to this audio effect in Live. No MIDI = waiting; audio is unchanged.");
}
void AttunementWindow::paint(juce::Graphics& g)
{
    const auto& look = static_cast<IndustrialLook&>(getLookAndFeel());
    drawEmote(g, displayed, look.palette());
}
void AttunementWindow::timerCallback() { displayed = processor.attunementReading(); repaint(); }

// Pixel-built eyes, mouths and modal ornaments give all 32 states a distinct silhouette, not just a label.
void AttunementWindow::drawEmote(juce::Graphics& g, const oppressor::AttunementReading& input, const MillPalette& p)
{
    auto r = input; r.emotion = std::clamp(r.emotion, 0, 31); r.tonic = std::clamp(r.tonic, 0, 11);
    const int family = r.mode(), contour = r.contour();
    const auto ink = r.active ? p.acid : p.muted;
    g.setColour(p.coal); g.fillRect(0, 0, 128, 128);
    g.setColour(p.muted.withAlpha(0.7f)); g.drawRect(0, 0, 128, 128, 1);
    g.setColour(p.fire); g.fillRect(3, 3, 3, 3); g.fillRect(122, 3, 3, 3);
    g.setColour(p.text); g.setFont(juce::FontOptions(11).withStyle("Bold"));
    g.drawText("ATTUNEMENT", 6, 6, 116, 14, juce::Justification::centred);
    g.saveState(); g.reduceClipRegion(5, 23, 118, 73);
    g.setColour(ink.withAlpha(0.06f));
    for (int y = 25; y < 96; y += 4) g.fillRect(5, y, 118, 1);
    // The skull-like iron mask is intentionally built from hard-edged blocks like a damaged pixel emote.
    g.setColour(ink.withAlpha(r.active ? 0.20f : 0.08f));
    g.fillRect(38, 31, 52, 8); g.fillRect(30, 39, 68, 39); g.fillRect(38, 78, 52, 9); g.fillRect(46, 87, 36, 5);
    g.setColour(ink);
    g.fillRect(38, 30, 52, 2); g.fillRect(29, 39, 2, 38); g.fillRect(97, 39, 2, 38);
    g.fillRect(38, 86, 10, 2); g.fillRect(82, 86, 8, 2);
    const auto accent = r.active ? p.fire : p.muted;
    // Mode ornaments: crown, rivets, horns, halo, crooked plate, tears, fault line, fractured antennae.
    g.setColour(accent);
    switch (family)
    {
        case 0: for (int x : { 48, 62, 76 }) g.fillRect(x, 25, 4, 9); break;
        case 1: g.fillRect(36, 36, 6, 6); g.fillRect(86, 36, 6, 6); g.fillRect(61, 36, 6, 4); break;
        case 2: g.fillRect(31, 25, 5, 18); g.fillRect(27, 23, 5, 5); g.fillRect(92, 25, 5, 18); g.fillRect(96, 23, 5, 5); break;
        case 3: g.drawRect(42, 24, 44, 6, 2); g.fillRect(22, 40, 5, 5); g.fillRect(101, 40, 5, 5); break;
        case 4: g.fillRect(48, 34, 33, 4); g.fillRect(72, 30, 12, 4); g.fillRect(25, 66, 8, 3); break;
        case 5: g.fillRect(42, 65, 4, 17); g.fillRect(82, 66, 4, 13); g.fillRect(40, 79, 8, 5); break;
        case 6: g.fillRect(62, 31, 3, 8); g.fillRect(58, 39, 4, 8); g.fillRect(63, 43, 5, 8); g.fillRect(23, 54, 4, 13); break;
        case 7: g.fillRect(40, 25, 6, 8); g.fillRect(35, 22, 5, 5); g.fillRect(87, 27, 12, 4); g.fillRect(100, 32, 5, 5); break;
    }
    // Melodic contour controls expression; the modal family also changes brow attitude and mouth geometry.
    g.setColour(ink);
    if (contour == 0)
    { g.fillRect(40, 52, 15, 4); g.fillRect(73, 52, 15, 4); }
    else if (contour == 1)
    {
        for (int x : { 40, 73 }) { g.fillRect(x, 51, 4, 8); g.fillRect(x + 4, 47, 7, 4); g.fillRect(x + 11, 51, 4, 8); }
    }
    else if (contour == 2)
    {
        g.fillRect(40, 51, 15, 10); g.fillRect(73, 51, 15, 10);
        g.setColour(p.coal); g.fillRect(44, 52, 6, 5); g.fillRect(78, 52, 6, 5);
    }
    else
    {
        for (int x : { 40, 73 }) for (int n = 0; n < 3; ++n)
        { g.fillRect(x + n * 4, 47 + n * 4, 4, 4); g.fillRect(x + 8 - n * 4, 47 + n * 4, 4, 4); }
    }
    g.setColour(accent);
    g.fillRect(39, 43 + family % 3, 16, 2); g.fillRect(73, 43 + (6 - family) % 3, 16, 2);
    g.fillRect(62, 62, 4, 4);
    const bool dark = family == 2 || family == 5 || family >= 6;
    g.setColour(ink);
    if (contour == 3)
    {
        g.fillRect(53, 69, 22, 15); g.setColour(p.coal); g.fillRect(57, 72, 14, 9);
        g.setColour(accent); for (int x = 56; x < 74; x += 6) g.fillRect(x, 69, 3, 4);
    }
    else if (contour == 2)
    { for (int i = 0; i < 5; ++i) g.fillRect(48 + i * 6, 73 + (i % 2) * 3, 6, 3); }
    else if (contour == 1)
    { g.fillRect(48, dark ? 77 : 71, 4, 5); g.fillRect(52, dark ? 73 : 76, 24, 4); g.fillRect(76, dark ? 77 : 71, 4, 5); }
    else g.fillRect(52, 74 + family % 2 * 3, 24, 3);
    g.restoreState();
    g.setColour(r.active ? p.text : p.muted); g.setFont(juce::FontOptions(12).withStyle("Bold"));
    g.drawFittedText(r.active ? oppressor::attunementEmotions[(size_t) r.emotion] : "Awaiting MIDI", 4, 97, 120, 15, juce::Justification::centred, 1);
    static constexpr const char* roots[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    g.setFont(juce::FontOptions(8.5f)); g.setColour(p.muted);
    const auto estimate = (family == 7 ? juce::String() : juce::String(roots[r.tonic]) + " ")
        + oppressor::attunementModes[(size_t) family] + " ~" + juce::String(r.confidence) + "%";
    if (r.active) g.drawFittedText(estimate, 3, 113, 122, 11, juce::Justification::centred, 1);
}
