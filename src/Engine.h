#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

#include "Region.h"

// Calcola il solo segnale degli effetti (stem wet), allineato alla voce e lungo
// almeno quanto lei: le code vanno oltre la fine. dry + risultato = bounce.
// Stesso codice per plugin e CLI. Non va chiamata dal thread audio.
juce::AudioBuffer<float> renderWet (const juce::AudioBuffer<float>& dry, double rate, double sourceRate,
                                    const std::vector<Region>& regions, double bpm);
