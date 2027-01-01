#pragma once
#include <juce_audio_formats/juce_audio_formats.h>

// WAV 32 bit float. Scrive su un file temporaneo: o riesce per intero o non lascia nulla.
inline bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double rate)
{
    juce::TemporaryFile temp (file);
    {
        std::unique_ptr<juce::OutputStream> stream = temp.getFile().createOutputStream();
        const auto writer = juce::WavAudioFormat().createWriterFor (
            stream, juce::AudioFormatWriterOptions()
                        .withSampleRate (rate)
                        .withNumChannels (audio.getNumChannels())
                        .withBitsPerSample (32)
                        .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()))
            return false;
    }
    return temp.overwriteTargetFileWithTemporary();
}
