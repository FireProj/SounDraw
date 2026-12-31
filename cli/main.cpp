// Render offline: WAV + regioni JSON -> bounce o solo effetti, con lo stesso motore del plugin.
#include <cstdio>

#include "Engine.h"
#include "Voice.h"

static int fail (const juce::String& message)
{
    std::fprintf (stderr, "Errore: %s\n", message.toRawUTF8());
    return 1;
}

int main (int argc, char** argv)
{
    const juce::ArgumentList args (argc, argv);
    if (args.size() < 3)
        return fail ("uso: soundraw-cli <voce.wav> <regioni.json> <uscita.wav> [--wet]");

    const auto input = args[0].resolveAsFile(), regionFile = args[1].resolveAsFile(), output = args[2].resolveAsFile();
    if (output == input || output == regionFile)
        return fail ("l'uscita non puo' sovrascrivere un file di ingresso");

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> probe (formats.createReaderFor (input));
    if (probe == nullptr)
        return fail ("voce non leggibile");
    const auto voice = Voice::load (input, probe->sampleRate);
    if (voice == nullptr)
        return fail ("voce non leggibile");

    const auto json = juce::JSON::parse (regionFile.loadFileAsString());
    const auto* list = json["regions"].getArray();
    if (list == nullptr)
        return fail ("JSON senza elenco 'regions'");

    std::vector<Region> regions;
    for (const auto& item : *list)
    {
        auto r = makeRegion ((int) regions.size() + 1, item["effect"].toString(),
                             (juce::int64) item["start"], (juce::int64) item["end"]);
        r.mix = (float) item.getProperty ("mix", r.mix);
        r.feedback = (float) item.getProperty ("feedback", r.feedback);
        if (item.hasProperty ("division"))
            r.division = choicesFor (r.effectType).indexOf (item["division"].toString());
        if (! effectTypes.contains (r.effectType) || r.start < 0 || r.end <= r.start || r.division < 0)
            return fail ("regione " + juce::String (r.id) + " non valida");
        regions.push_back (r);
    }

    const auto effects = renderEffects (voice->audio, voice->rate, voice->sourceRate, regions,
                                        (double) json.getProperty ("bpm", 120.0));
    juce::AudioBuffer<float> result;
    result.makeCopyOf (args.containsOption ("--wet") ? effects.wet : mixdown (voice->audio, effects));

    juce::TemporaryFile temp (output);
    {
        std::unique_ptr<juce::OutputStream> stream = temp.getFile().createOutputStream();
        const auto writer = juce::WavAudioFormat().createWriterFor (
            stream, juce::AudioFormatWriterOptions()
                        .withSampleRate (voice->rate)
                        .withNumChannels (result.getNumChannels())
                        .withBitsPerSample (32)
                        .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (result, 0, result.getNumSamples()))
            return fail ("scrittura fallita");
    }
    if (! temp.overwriteTargetFileWithTemporary())
        return fail ("scrittura fallita");

    std::printf ("OK: %d campioni, %d canali, %.0f Hz, anticipo %d campioni\n",
                 result.getNumSamples(), result.getNumChannels(), voice->rate, effects.preRoll);
    return 0;
}
