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
    float feedback = 0.4f; // solo Throw: quanto si ripete, 0..0.85
    int division = 2;      // indice in choicesFor (effectType)
};

inline const juce::StringArray effectTypes { "throw", "reverse", "stutter" };

// Durate musicali di ogni effetto e relativi battiti (quarti).
inline const juce::StringArray& choicesFor (const juce::String& effect)
{
    static const juce::StringArray echo { "1/2", "1/4", "1/8 puntato", "1/8", "1/16" },
                                   swell { "1 battito", "2 battiti", "4 battiti", "8 battiti" },
                                   chop { "1/4", "1/8", "1/16", "1/32" };
    return effect == "reverse" ? swell : effect == "stutter" ? chop : echo;
}

inline double beatsFor (const juce::String& effect, int division)
{
    static constexpr double echo[] { 2.0, 1.0, 0.75, 0.5, 0.25 }, swell[] { 1.0, 2.0, 4.0, 8.0 },
                            chop[] { 1.0, 0.5, 0.25, 0.125 };
    const int i = juce::jlimit (0, choicesFor (effect).size() - 1, division);
    return effect == "reverse" ? swell[i] : effect == "stutter" ? chop[i] : echo[i];
}

// Regione nuova con i valori iniziali del suo effetto.
inline Region makeRegion (int id, const juce::String& effect, juce::int64 start = 0, juce::int64 end = 0)
{
    Region r { id, effect, start, end };
    if (effect == "reverse") { r.mix = 0.7f; r.division = 1; }
    if (effect == "stutter") { r.mix = 1.0f; r.division = 1; }
    return r;
}

// Riporta i parametri nei limiti (file di progetto o JSON scritti a mano).
inline Region sanitised (Region r)
{
    r.mix = std::isfinite (r.mix) ? juce::jlimit (0.0f, 1.0f, r.mix) : 0.6f;
    r.feedback = std::isfinite (r.feedback) ? juce::jlimit (0.0f, 0.85f, r.feedback) : 0.4f;
    r.division = juce::jlimit (0, choicesFor (r.effectType).size() - 1, r.division);
    return r;
}
