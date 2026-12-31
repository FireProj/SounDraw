#pragma once
#include <juce_core/juce_core.h>

// Posizioni in campioni del FILE voce (indipendenti dal sample rate di FL):
// start incluso, end escluso.
struct Region
{
    int id = 0;
    juce::String effectType;
    juce::int64 start = 0, end = 0;
    float mix = 0.6f;      // volume dell'effetto, 0..1
    float feedback = 0.4f; // Throw: quanto si ripete, 0..0.85
    int division = 2;      // indice in divisions
};

inline const juce::StringArray effectTypes { "throw", "reverse", "stutter" };

// Durate musicali e relativi battiti (quarti).
inline const juce::StringArray divisions { "1/2", "1/4", "1/8 puntato", "1/8", "1/16" };
inline constexpr double divisionBeats[] { 2.0, 1.0, 0.75, 0.5, 0.25 };

// Riporta i parametri nei limiti (file di progetto o JSON scritti a mano).
inline Region sanitised (Region r)
{
    r.mix = std::isfinite (r.mix) ? juce::jlimit (0.0f, 1.0f, r.mix) : 0.6f;
    r.feedback = std::isfinite (r.feedback) ? juce::jlimit (0.0f, 0.85f, r.feedback) : 0.4f;
    r.division = juce::jlimit (0, divisions.size() - 1, r.division);
    return r;
}
