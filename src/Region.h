#pragma once
#include <juce_core/juce_core.h>

// Posizioni in campioni del FILE voce (indipendenti dal sample rate di FL):
// start incluso, end escluso.
struct Region
{
    int id = 0;
    juce::String effectType;
    juce::int64 start = 0, end = 0;
};

inline const juce::StringArray effectTypes { "throw", "reverse", "stutter" };
