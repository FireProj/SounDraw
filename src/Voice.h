#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>

// Traccia vocale caricata. Immutabile dopo la creazione.
struct Voice
{
    juce::AudioBuffer<float> source;  // come nel file
    juce::AudioBuffer<float> audio;   // al sample rate dell'host, quello che suona
    double sourceRate = 0.0, rate = 0.0;

    // nullptr se il file non e' leggibile, e' vuoto o supera 20 minuti.
    static std::shared_ptr<const Voice> load (const juce::File&, double hostRate);
    static std::shared_ptr<const Voice> resample (const Voice&, double hostRate);
};
