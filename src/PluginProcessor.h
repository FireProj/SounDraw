#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>

#include "Engine.h"
#include "Player.h"
#include "Region.h"
#include "Voice.h"

// La voce con gli effetti e' calcolata in anticipo (fuori dal thread audio) e
// sommata all'ingresso, agganciata al transport.
struct Rendered
{
    std::shared_ptr<const Voice> voice;
    Effects effects;
    juce::AudioBuffer<float> audio; // voce + effetti, ingressi e code compresi
};

struct Export
{
    juce::File file;     // vuoto se l'esportazione fallisce
    int bar = 1;         // battuta a cui mettere la clip
    int voiceBar = 1;    // battuta in cui la voce entra cosi' facendo
};

class SounDrawProcessor final : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster,
                                private juce::Timer
{
public:
    SounDrawProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return tailSeconds.load(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Editor (mai dal thread audio) ---
    bool loadVoice (const juce::File&);
    std::shared_ptr<const Voice> getVoice() const;
    std::shared_ptr<const Rendered> getRendered() const;
    void updateForTempo(); // ricalcola se il BPM di FL e' cambiato (lo fa il timer)
    juce::File getVoiceFile() const;

    std::vector<Region> getRegions() const;
    void setRegions (std::vector<Region>);

    int getStartBar() const { return startBar.load(); }
    void setStartBar (int);

    void toggleLocalPlay() { localPlaying.store (! localPlaying.load()); }
    // Secondi di effetto che cadono prima dello zero del progetto (quindi non si sentono in FL).
    double getCutPreRollSeconds() const;
    // WAV per la playlist: bounce, oppure solo effetti. Inizia sempre su una battuta.
    Export exportAudio (bool wetOnly, const juce::File& folder);
    void seek (juce::int64 sourceSample);
    bool isPlaying() const { return localPlaying.load() || hostPlaying.load(); }
    bool isHostPlaying() const { return hostPlaying.load(); }
    juce::int64 getPlayPosition() const { return shownPosition.load(); } // campioni del file

private:
    void timerCallback() override { updateForTempo(); }
    double getHostRate() const;
    void rebuild (std::shared_ptr<const Voice>);
    void freeRetired();
    void markDirty();

    juce::CriticalSection lock; // protegge il modello: il thread audio non lo usa mai
    std::shared_ptr<const Rendered> rendered;
    std::vector<std::shared_ptr<const Rendered>> retired;
    juce::File voiceFile;
    std::vector<Region> regions;
    double hostRate = 44100.0; // aggiornato da prepareToPlay
    double renderedBpm = 120.0;

    // Passaggio lock-free verso l'audio (hazard pointer).
    std::atomic<const Rendered*> current { nullptr }, held { nullptr }, acquiring { nullptr };

    std::atomic<bool> localPlaying { false }, hostPlaying { false };
    std::atomic<juce::int64> seekTarget { -1 }, shownPosition { 0 };
    std::atomic<int> startBar { 1 };
    std::atomic<double> hostBpm { 120.0 }, tailSeconds { 0.0 }, hostBeatsPerBar { 4.0 };

    // Solo thread audio.
    Player player;
    juce::int64 localPosition = 0;
    bool wasLocal = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SounDrawProcessor)
};
