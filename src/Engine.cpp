#include "Engine.h"

namespace
{
constexpr float ceiling = 0.989f; // -0,1 dBFS

struct Span
{
    int start, end, delay, tail; // campioni al rate di lavoro
};

// Eco sul finale: la regione entra in un delay a tempo, le ripetizioni
// continuano dopo la fine e si scuriscono a ogni giro.
void addThrow (juce::AudioBuffer<float>& wet, const juce::AudioBuffer<float>& dry,
               const Region& r, const Span& s, double rate)
{
    const int length = s.end - s.start, total = length + s.tail;
    const int fade = juce::jmin (juce::roundToInt (0.005 * rate), length / 2);
    const int endFade = juce::jmin (juce::roundToInt (0.25 * rate), s.tail);
    const auto coefficient = [rate] (double hz) { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / rate)); };
    const float low = coefficient (5000.0), high = coefficient (200.0);

    std::vector<float> line ((size_t) s.delay);
    for (int c = 0; c < dry.getNumChannels(); ++c)
    {
        std::fill (line.begin(), line.end(), 0.0f);
        float lp = 0.0f, hp = 0.0f;
        const float* in = dry.getReadPointer (c, s.start);
        float* out = wet.getWritePointer (c, s.start);

        for (int i = 0, pos = 0; i < total; ++i, pos = (pos + 1) % s.delay)
        {
            float x = 0.0f;
            if (i < length)
            {
                // Dissolvenze ai bordi della regione, contro i click.
                const int edge = juce::jmin (i, length - 1 - i);
                x = in[i] * (edge < fade ? (float) edge / (float) fade : 1.0f);
            }

            const float echo = line[(size_t) pos];
            lp += low * (echo - lp);
            hp += high * (lp - hp);
            line[(size_t) pos] = x + r.feedback * (lp - hp);

            const int left = total - i;
            out[i] += r.mix * echo * (left < endFade ? (float) left / (float) endFade : 1.0f);
        }
    }
}

// Abbassa SOLO gli effetti dove la somma con la voce supererebbe il tetto:
// la voce dry resta identica. Guadagno con attacco anticipato e rilascio dolce.
void limit (juce::AudioBuffer<float>& wet, const juce::AudioBuffer<float>& dry, double rate)
{
    const int n = wet.getNumSamples(), channels = wet.getNumChannels();
    std::vector<float> gain ((size_t) n, 1.0f);

    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < n; ++i)
        {
            const float w = wet.getSample (c, i);
            const float d = i < dry.getNumSamples() ? dry.getSample (c, i) : 0.0f;
            const float sum = d + w;
            if (std::abs (sum) > ceiling && w * sum > 0.0f)
                gain[(size_t) i] = juce::jmin (gain[(size_t) i],
                                               juce::jlimit (0.0f, 1.0f, (std::copysign (ceiling, w) - d) / w));
        }

    const float release = 1.0f / (float) (0.05 * rate), attack = 1.0f / (float) (0.005 * rate);
    for (size_t i = 1; i < gain.size(); ++i)
        gain[i] = juce::jmin (gain[i], gain[i - 1] + release);
    for (size_t i = gain.size(); i-- > 1;)
        gain[i - 1] = juce::jmin (gain[i - 1], gain[i] + attack);

    for (int c = 0; c < channels; ++c)
        juce::FloatVectorOperations::multiply (wet.getWritePointer (c), gain.data(), n);
}
} // namespace

juce::AudioBuffer<float> renderWet (const juce::AudioBuffer<float>& dry, double rate, double sourceRate,
                                    const std::vector<Region>& regions, double bpm)
{
    const juce::ScopedNoDenormals noDenormals; // come il thread audio: risultati identici

    // Ordine per id: la somma non dipende dall'ordine in cui arrivano.
    auto ordered = regions;
    std::sort (ordered.begin(), ordered.end(), [] (const Region& a, const Region& b) { return a.id < b.id; });

    const int frames = dry.getNumSamples();
    const auto toRate = [&] (juce::int64 s)
    {
        return (int) juce::jlimit ((juce::int64) 0, (juce::int64) frames,
                                   (juce::int64) std::llround ((double) s * rate / sourceRate));
    };

    std::vector<std::pair<Region, Span>> jobs;
    int total = frames;
    for (const auto& region : ordered)
    {
        const auto r = sanitised (region);
        Span s { toRate (r.start), toRate (r.end), 0, 0 };
        if (r.effectType != "throw" || s.end <= s.start || r.mix <= 0.0f) // Reverse e Stutter: fase 4
            continue;

        s.delay = juce::jmax (1, juce::roundToInt (divisionBeats[r.division] * 60.0 / juce::jlimit (20.0, 999.0, bpm) * rate));
        // Coda fino a -60 dB, al massimo 30 secondi.
        const int repeats = r.feedback > 0.001f ? (int) std::ceil (std::log (0.001) / std::log ((double) r.feedback)) : 1;
        s.tail = (int) juce::jmin ((double) s.delay * (repeats + 1), 30.0 * rate);
        total = juce::jmax (total, s.end + s.tail);
        jobs.push_back ({ r, s });
    }

    juce::AudioBuffer<float> wet (dry.getNumChannels(), total);
    wet.clear();
    for (const auto& [r, s] : jobs)
        addThrow (wet, dry, r, s, rate);
    if (! jobs.empty())
        limit (wet, dry, rate);
    return wet;
}
