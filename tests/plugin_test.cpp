// Test del plugin senza host. Con un percorso come argomento salva anche lo screenshot.
#include <cmath>
#include <cstdio>
#include <memory>

#include "PluginProcessor.h"

static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FALLITO riga %d: %s\n", __LINE__, #x); ++failures; } } while (false)

// Sinusoide, impulso e fondo scala: tutto deve uscire identico al campione.
static void checkPassthrough (juce::AudioProcessor& p, int channels, int blockSize)
{
    p.prepareToPlay (48000.0, blockSize);
    juce::AudioBuffer<float> buffer (channels, blockSize);
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < blockSize; ++i)
            buffer.setSample (c, i, i == 0 ? 1.0f : 0.5f * std::sin (0.03f * (float) (i + c * 7)));

    juce::AudioBuffer<float> expected;
    expected.makeCopyOf (buffer);
    juce::MidiBuffer midi;
    p.processBlock (buffer, midi);

    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < blockSize; ++i)
            CHECK (juce::exactlyEqual (buffer.getSample (c, i), expected.getSample (c, i)));
    p.releaseResources();
}

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> plugin (createPluginFilter());
    CHECK (plugin->getLatencySamples() == 0);

    for (auto set : { juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo() })
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (set);
        layout.outputBuses.add (set);
        CHECK (plugin->setBusesLayout (layout));
        for (int blockSize : { 1, 64, 441, 512, 4096 })
            checkPassthrough (*plugin, set.size(), blockSize);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    CHECK (editor != nullptr && editor->getWidth() > 0 && editor->getHeight() > 0);

    if (argc > 1 && editor != nullptr)
    {
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::FileOutputStream out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        CHECK (out.openedOk() && out.setPosition (0) && out.truncate().wasOk()
               && juce::PNGImageFormat().writeImageToStream (image, out));
    }

    std::printf (failures == 0 ? "Tutti i test OK\n" : "%d controlli falliti\n", failures);
    return failures == 0 ? 0 : 1;
}
