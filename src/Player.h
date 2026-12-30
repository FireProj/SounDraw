#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Somma la voce all'uscita seguendo una posizione, con dissolvenze di 5 ms
// su stop e salti per evitare click. Nessuna allocazione.
class Player
{
public:
    void prepare (double sampleRate) { fadeLength = juce::jmax (1, (int) (0.005 * sampleRate)); reset(); }
    void reset() { playing = false; fadeIn = fadeOut = 0; }

    // position: campione della voce corrispondente all'inizio del blocco (anche negativo).
    void process (juce::AudioBuffer<float>& out, const juce::AudioBuffer<float>& voice,
                  bool shouldPlay, juce::int64 position)
    {
        // FL puo' oscillare di un campione: non e' un salto.
        const bool contiguous = playing && shouldPlay && std::abs (position - next) <= 2;
        if (contiguous)
            position = next;
        else
        {
            if (playing) { tail = next; fadeOut = fadeLength; }
            // Partendo dall'inizio la voce non va attenuata: il primo transiente resta intero.
            fadeIn = (shouldPlay && position > 0) ? fadeLength : 0;
        }

        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            if (shouldPlay)
            {
                const float gain = fadeIn > 0 ? 1.0f - (float) fadeIn-- / (float) fadeLength : 1.0f;
                add (out, i, voice, position + i, gain);
            }
            if (fadeOut > 0)
                add (out, i, voice, tail++, (float) fadeOut-- / (float) fadeLength);
        }

        playing = shouldPlay;
        next = position + out.getNumSamples();
    }

private:
    static void add (juce::AudioBuffer<float>& out, int i, const juce::AudioBuffer<float>& voice,
                     juce::int64 pos, float gain)
    {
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
