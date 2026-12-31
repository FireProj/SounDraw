#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

#include "Region.h"

struct Effects
{
    // Solo gli effetti (stem wet). Il campione preRoll corrisponde all'inizio della
    // voce; il buffer copre ingressi anticipati e code.
    juce::AudioBuffer<float> wet;
    std::vector<float> dryGain; // uno per campione voce: meno di 1 dove un effetto la sostituisce
    int preRoll = 0;
};

// Stesso codice per plugin e CLI. Non vanno chiamate dal thread audio.
Effects renderEffects (const juce::AudioBuffer<float>& dry, double rate, double sourceRate,
                       const std::vector<Region>& regions, double bpm);

// Bounce: voce (attenuata dove serve) + effetti, stesso allineamento di wet.
juce::AudioBuffer<float> mixdown (const juce::AudioBuffer<float>& dry, const Effects&);
