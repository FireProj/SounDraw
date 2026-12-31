#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Audio da suonare: il campione preRoll corrisponde all'inizio della voce.
struct Clip
{
    const juce::AudioBuffer<float>* audio = nullptr;
    int preRoll = 0;
};

// Somma la voce all'uscita seguendo una posizione, con dissolvenze di 5 ms
// su stop e salti per evitare click. Nessuna allocazione.
class Player
{
public:
    void prepare (double sampleRate) { fadeLength = juce::jmax (1, (int) (0.005 * sampleRate)); reset(); }
    void reset() { playing = false; fadeIn = fadeOut = 0; }

    // position: campione della voce a inizio blocco (negativo prima dell'attacco).
    // previous: audio sostituito proprio ora (o vuoto); si incrocia col nuovo.
    void process (juce::AudioBuffer<float>& out, Clip clip, bool shouldPlay, juce::int64 position, Clip previous = {})
    {
        // FL puo' oscillare di un campione: non e' un salto.
        const bool contiguous = playing && shouldPlay && std::abs (position - next) <= 2;
        if (contiguous)
            position = next;
        else
        {
            previous = {}; // si incrocia solo se si stava gia' suonando
            if (playing) { tail = next; fadeOut = fadeLength; }
            // Partendo dall'inizio la voce non va attenuata: il primo transiente resta intero.
            fadeIn = (shouldPlay && position > 0) ? fadeLength : 0;
        }

        const int crossfade = juce::jmin (fadeLength, out.getNumSamples());
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            if (shouldPlay)
            {
                const float gain = fadeIn > 0 ? 1.0f - (float) fadeIn-- / (float) fadeLength : 1.0f;
                const float mix = previous.audio != nullptr && i < crossfade ? (float) i / (float) crossfade : 1.0f;
                add (out, i, clip, position + i, gain * mix);
                if (mix < 1.0f)
                    add (out, i, previous, position + i, gain * (1.0f - mix));
            }
            if (fadeOut > 0)
                add (out, i, clip, tail++, (float) fadeOut-- / (float) fadeLength);
        }

        playing = shouldPlay;
        next = position + out.getNumSamples();
    }

private:
    static void add (juce::AudioBuffer<float>& out, int i, Clip clip, juce::int64 position, float gain)
    {
        const auto& voice = *clip.audio;
        const auto pos = position + clip.preRoll;
        if (pos < 0 || pos >= voice.getNumSamples())
            return;
        const int p = (int) pos, voiceChannels = voice.getNumChannels(), outs = out.getNumChannels();
        for (int c = 0; c < outs; ++c)
        {
            // File stereo su uscita mono: media dei canali. File mono: su tutte le uscite.
            const float s = (outs == 1 && voiceChannels == 2)
                                ? 0.5f * (voice.getSample (0, p) + voice.getSample (1, p))
                                : voice.getSample (juce::jmin (c, voiceChannels - 1), p);
            out.addSample (c, i, gain * s);
        }
    }

    bool playing = false;
    juce::int64 next = 0, tail = 0;
    int fadeLength = 1, fadeIn = 0, fadeOut = 0;
};
