#include "Engine.h"

namespace
{
constexpr float ceiling = 0.989f; // -0,1 dBFS

struct Span
{
    int start, end; // campioni voce al rate di lavoro
    int unit;       // durata musicale: eco, ingresso o passo
    int tail;       // solo Throw
};

// Rampa 0..1 ai due bordi di un tratto lungo length.
float edges (int i, int length, int fade)
{
    const int edge = juce::jmin (i, length - 1 - i);
    return edge < fade ? (float) edge / (float) juce::jmax (1, fade) : 1.0f;
}

// Eco sul finale: la regione entra in un delay a tempo, le ripetizioni
// continuano dopo la fine e si scuriscono a ogni giro.
void addThrow (juce::AudioBuffer<float>& wet, int preRoll, const juce::AudioBuffer<float>& dry,
               const Region& r, const Span& s, double rate)
{
    const int length = s.end - s.start, total = length + s.tail;
    const int fade = juce::jmin (juce::roundToInt (0.005 * rate), length / 2);
    const int endFade = juce::jmin (juce::roundToInt (0.25 * rate), s.tail);
    const auto coefficient = [rate] (double hz) { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / rate)); };
    const float low = coefficient (5000.0), high = coefficient (200.0);

    std::vector<float> line ((size_t) s.unit);
    for (int c = 0; c < dry.getNumChannels(); ++c)
    {
        std::fill (line.begin(), line.end(), 0.0f);
        float lp = 0.0f, hp = 0.0f;
        const float* in = dry.getReadPointer (c, s.start);
        float* out = wet.getWritePointer (c, preRoll + s.start);

        for (int i = 0, pos = 0; i < total; ++i, pos = (pos + 1) % s.unit)
        {
            const float x = i < length ? in[i] * edges (i, length, fade) : 0.0f;
            const float echo = line[(size_t) pos];
            lp += low * (echo - lp);
            hp += high * (lp - hp);
            line[(size_t) pos] = x + r.feedback * (lp - hp);

            const int left = total - i;
            out[i] += r.mix * echo * (left < endFade ? (float) left / (float) endFade : 1.0f);
        }
    }
}

// Reverse reverb: la parola rovesciata entra nel riverbero e la coda, rigirata,
// cresce fino all'attacco. Finisce dove inizia la regione: il transiente resta li'.
void addReverse (juce::AudioBuffer<float>& wet, int preRoll, const juce::AudioBuffer<float>& dry,
                 const Region& r, const Span& s, double rate)
{
    const int length = s.end - s.start, swell = s.unit, channels = dry.getNumChannels();
    juce::AudioBuffer<float> work (channels, length + swell);
    work.clear();
    for (int c = 0; c < channels; ++c)
    {
        work.copyFrom (c, 0, dry, c, s.start, length);
        work.reverse (c, 0, length);
    }

    juce::Reverb reverb;
    reverb.setParameters ({ 0.85f, 0.4f, 1.0f, 0.0f, 1.0f, 0.0f });
    reverb.setSampleRate (rate);
    if (channels > 1)
        reverb.processStereo (work.getWritePointer (0), work.getWritePointer (1), work.getNumSamples());
    else
        reverb.processMono (work.getWritePointer (0), work.getNumSamples());

    // Livello riferito alla parola: al 100% il picco dell'ingresso e' il suo.
    const float peak = work.getMagnitude (length, swell);
    if (peak <= 1.0e-6f)
        return;
    const float gain = r.mix * dry.getMagnitude (s.start, length) / peak;
    const int endFade = juce::jmin (juce::roundToInt (0.005 * rate), swell / 2);

    for (int c = 0; c < channels; ++c)
    {
        const float* tail = work.getReadPointer (c, length);
        float* out = wet.getWritePointer (c);
        // k = distanza dall'attacco.
        for (int k = 1; k <= swell; ++k)
        {
            const int i = preRoll + s.start - k;
            const float farFade = juce::jmin (1.0f, 2.0f * (float) (swell - k) / (float) swell);
            const float nearFade = k <= endFade ? (float) (k - 1) / (float) endFade : 1.0f;
            out[i] += gain * farFade * nearFade * tail[k - 1];
        }
    }
}

// Stutter: l'inizio della regione, ripetuto a tempo, prende il posto della voce.
// Sovrapposto a un altro Stutter, vince quello disegnato dopo.
void putStutter (juce::AudioBuffer<float>& replaced, std::vector<float>& dryGain, int preRoll,
                 const juce::AudioBuffer<float>& dry, const Region& r, const Span& s, double rate, double step)
{
    const int length = s.end - s.start, channels = dry.getNumChannels();
    const int regionFade = juce::jmin (juce::roundToInt (0.003 * rate), length / 2);
    const int sliceFade = juce::jmin (juce::roundToInt (0.003 * rate), s.unit / 2);

    juce::AudioBuffer<float> chopped (channels, length);
    for (int k = 0, from = 0; from < length; ++k)
    {
        // Confini calcolati dal passo esatto: nessuna deriva dal tempo.
        const int to = juce::jmin (length, juce::jmax (from + 1, (int) std::llround ((k + 1) * step)));
        const int slice = to - from;
        for (int j = 0; j < slice; ++j)
        {
            // La prima fetta tiene l'attacco originale: si sfuma solo in uscita.
            const int edge = k == 0 ? slice - 1 - j : juce::jmin (j, slice - 1 - j);
            const float env = edge < sliceFade ? (float) edge / (float) juce::jmax (1, sliceFade) : 1.0f;
            const int read = s.start + juce::jmin (j, dry.getNumSamples() - 1 - s.start);
            for (int c = 0; c < channels; ++c)
                chopped.setSample (c, from + j, env * dry.getSample (c, read));
        }
        from = to;
    }

    // Compensazione del volume percepito (RMS), entro +/- 6 dB.
    double before = 0.0, after = 0.0;
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < length; ++i)
        {
            before += juce::square ((double) dry.getSample (c, s.start + i));
            after += juce::square ((double) chopped.getSample (c, i));
        }
    const float level = after > 1.0e-12 ? (float) juce::jlimit (0.5, 2.0, std::sqrt (before / after)) : 1.0f;

    for (int i = 0; i < length; ++i)
    {
        const float g = r.mix * edges (i, length, regionFade);
        dryGain[(size_t) (s.start + i)] *= 1.0f - g;
        for (int c = 0; c < channels; ++c)
        {
            float& out = replaced.getWritePointer (c)[preRoll + s.start + i];
            out = out * (1.0f - g) + g * level * chopped.getSample (c, i);
        }
    }
}

// Abbassa SOLO gli effetti dove la somma con la voce supererebbe il tetto.
// Guadagno con attacco anticipato e rilascio dolce.
void limit (Effects& fx, const juce::AudioBuffer<float>& dry, double rate)
{
    const int n = fx.wet.getNumSamples(), channels = fx.wet.getNumChannels();
    std::vector<float> gain ((size_t) n, 1.0f);

    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < n; ++i)
        {
            const int v = i - fx.preRoll;
            const float w = fx.wet.getSample (c, i);
            const float d = v >= 0 && v < dry.getNumSamples() ? dry.getSample (c, v) * fx.dryGain[(size_t) v] : 0.0f;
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
        juce::FloatVectorOperations::multiply (fx.wet.getWritePointer (c), gain.data(), n);
}
} // namespace

Effects renderEffects (const juce::AudioBuffer<float>& dry, double rate, double sourceRate,
                       const std::vector<Region>& regions, double bpm)
{
    const juce::ScopedNoDenormals noDenormals; // come il thread audio: risultati identici

    // Ordine per id: il risultato non dipende dall'ordine in cui arrivano.
    auto ordered = regions;
    std::sort (ordered.begin(), ordered.end(), [] (const Region& a, const Region& b) { return a.id < b.id; });

    const int frames = dry.getNumSamples(), channels = dry.getNumChannels();
    const auto toRate = [&] (juce::int64 s)
    {
        return (int) juce::jlimit ((juce::int64) 0, (juce::int64) frames,
                                   (juce::int64) std::llround ((double) s * rate / sourceRate));
    };
    const double beat = 60.0 / juce::jlimit (20.0, 999.0, bpm) * rate;

    Effects fx;
    std::vector<std::pair<Region, Span>> jobs;
    int end = frames;
    for (const auto& region : ordered)
    {
        const auto r = sanitised (region);
        Span s { toRate (r.start), toRate (r.end), 0, 0 };
        if (s.end <= s.start || r.mix <= 0.0f)
            continue;
        s.unit = juce::jmax (1, juce::roundToInt (beatsFor (r.effectType, r.division) * beat));

        if (r.effectType == "throw")
        {
            // Coda fino a -60 dB, al massimo 30 secondi.
            const int repeats = r.feedback > 0.001f ? (int) std::ceil (std::log (0.001) / std::log ((double) r.feedback)) : 1;
            s.tail = (int) juce::jmin ((double) s.unit * (repeats + 1), 30.0 * rate);
            end = juce::jmax (end, s.end + s.tail);
        }
        else if (r.effectType == "reverse")
            fx.preRoll = juce::jmax (fx.preRoll, s.unit - s.start);

        jobs.push_back ({ r, s });
    }

    fx.wet.setSize (channels, fx.preRoll + end);
    fx.wet.clear();
    fx.dryGain.assign ((size_t) frames, 1.0f);
    juce::AudioBuffer<float> replaced (channels, fx.preRoll + end);
    replaced.clear();

    for (const auto& [r, s] : jobs)
    {
        if (r.effectType == "throw")
            addThrow (fx.wet, fx.preRoll, dry, r, s, rate);
        else if (r.effectType == "reverse")
            addReverse (fx.wet, fx.preRoll, dry, r, s, rate);
        else if (r.effectType == "stutter")
            putStutter (replaced, fx.dryGain, fx.preRoll, dry, r, s, rate, beatsFor (r.effectType, r.division) * beat);
    }

    for (int c = 0; c < channels; ++c)
        fx.wet.addFrom (c, 0, replaced, c, 0, replaced.getNumSamples());
    if (! jobs.empty())
        limit (fx, dry, rate);
    return fx;
}

juce::AudioBuffer<float> mixdown (const juce::AudioBuffer<float>& dry, const Effects& fx)
{
    const juce::ScopedNoDenormals noDenormals;
    juce::AudioBuffer<float> out;
    out.makeCopyOf (fx.wet);
    for (int c = 0; c < out.getNumChannels(); ++c)
    {
        float* o = out.getWritePointer (c, fx.preRoll);
        const float* d = dry.getReadPointer (c);
        for (int i = 0; i < dry.getNumSamples(); ++i)
            o[i] += d[i] * fx.dryGain[(size_t) i];
    }
    return out;
}
