#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>

#include "Player.h"
#include "Region.h"
#include "Voice.h"

// Fase 2: la voce caricata viene sommata all'ingresso, agganciata al transport.
// Le regioni si disegnano e si salvano ma non cambiano ancora il suono.
class SounDrawProcessor final : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster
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
    double getTailLengthSeconds() const override { return 0.0; }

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
    juce::File getVoiceFile() const;

    std::vector<Region> getRegions() const;
    void setRegions (std::vector<Region>);

    int getStartBar() const { return startBar.load(); }
    void setStartBar (int);

    void toggleLocalPlay() { localPlaying.store (! localPlaying.load()); }
    void seek (juce::int64 sourceSample);
    bool isPlaying() const { return localPlaying.load() || hostPlaying.load(); }
    bool isHostPlaying() const { return hostPlaying.load(); }
    juce::int64 getPlayPosition() const { return shownPosition.load(); } // campioni del file

private:
    double getHostRate() const;
    void publish (std::shared_ptr<const Voice>);
    void freeRetired();
    void markDirty();

    juce::CriticalSection lock; // protegge il modello: il thread audio non lo usa mai
    std::shared_ptr<const Voice> voice;
    std::vector<std::shared_ptr<const Voice>> retired;
    juce::File voiceFile;
    std::vector<Region> regions;
    double hostRate = 44100.0; // aggiornato da prepareToPlay

    // Passaggio lock-free verso l'audio (hazard pointer).
    std::atomic<const Voice*> current { nullptr }, inUse { nullptr };

    std::atomic<bool> localPlaying { false }, hostPlaying { false };
    std::atomic<juce::int64> seekTarget { -1 }, shownPosition { 0 };
    std::atomic<int> startBar { 1 };

    // Solo thread audio.
    Player player;
    juce::int64 localPosition = 0;
    double bpm = 120.0, beatsPerBar = 4.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SounDrawProcessor)
};
