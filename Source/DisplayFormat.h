#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

// Host automation text and editor values share one three-decimal ceiling without changing audio precision.
inline juce::String formatNumber(double value)
{
    if (!std::isfinite(value)) return "0";
    if (std::abs(value) < 0.0005) value = 0;
    auto text = juce::String(value, 3);
    while (text.endsWithChar('0')) text = text.dropLastCharacters(1);
    if (text.endsWithChar('.')) text = text.dropLastCharacters(1);
    return text;
}
