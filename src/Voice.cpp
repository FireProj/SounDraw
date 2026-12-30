#include "Voice.h"

static juce::AudioBuffer<float> convert (const juce::AudioBuffer<float>& in, double from, double to)
{
    if (juce::exactlyEqual (from, to))
        return in;

    const double ratio = from / to;
    const int length = (int) std::llround (in.getNumSamples() / ratio);
    // Il filtro sinc ritarda: si scartano i primi campioni per non spostare i transienti.
    const int skip = juce::roundToInt (juce::WindowedSincInterpolator::getBaseLatency() / ratio);
    juce::AudioBuffer<float> out (in.getNumChannels(), length);
    std::vector<float> temp ((size_t) (length + skip));

    for (int c = 0; c < in.getNumChannels(); ++c)
    {
        juce::WindowedSincInterpolator interpolator;
        interpolator.process (ratio, in.getReadPointer (c), temp.data(), length + skip,
                              in.getNumSamples(), 0);
        out.copyFrom (c, 0, temp.data() + skip, length);
    }
    return out;
}

std::shared_ptr<const Voice> Voice::resample (const Voice& v, double hostRate)
{
    auto result = std::make_shared<Voice>();
    result->source = v.source;
    result->sourceRate = v.sourceRate;
    result->rate = hostRate;
    result->audio = convert (v.source, v.sourceRate, hostRate);
    return result;
}

std::shared_ptr<const Voice> Voice::load (const juce::File& file, double hostRate)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->sampleRate <= 0 || reader->lengthInSamples <= 0
        || reader->lengthInSamples > (juce::int64) (reader->sampleRate * 20 * 60))
        return nullptr;

    Voice v;
    v.sourceRate = reader->sampleRate;
    v.source.setSize ((int) juce::jmin (reader->numChannels, 2u), (int) reader->lengthInSamples);
    if (! reader->read (&v.source, 0, v.source.getNumSamples(), 0, true, true))
        return nullptr;

    return resample (v, hostRate);
}
