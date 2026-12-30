#include "PluginProcessor.h"
#include "PluginEditor.h"

SounDrawProcessor::SounDrawProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool SounDrawProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == layouts.getMainInputChannelSet()
           && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void SounDrawProcessor::prepareToPlay (double sampleRate, int)
{
    player.prepare (sampleRate);
    {
        const juce::ScopedLock sl (lock);
        hostRate = sampleRate;
    }
    const auto v = getVoice();
    if (v != nullptr && ! juce::exactlyEqual (v->rate, sampleRate))
    {
        localPosition = (juce::int64) ((double) localPosition * sampleRate / v->rate);
        publish (Voice::resample (*v, sampleRate));
    }
}

void SounDrawProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    const Voice* v = nullptr;
    do
    {
        v = current.load();
        inUse.store (v);
    } while (v != current.load());

    bool hostRunning = false;
    juce::int64 hostPosition = 0;
    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
        {
            if (const auto b = info->getBpm())
                bpm = *b > 0 ? *b : bpm;
            if (const auto s = info->getTimeSignature())
                beatsPerBar = 4.0 * s->numerator / juce::jmax (1, s->denominator);
            if (const auto t = info->getTimeInSamples())
            {
                hostRunning = info->getIsPlaying();
                hostPosition = *t;
            }
        }
    hostPlaying.store (hostRunning);

    if (v != nullptr)
    {
        const auto seekTo = seekTarget.exchange (-1);
        if (seekTo >= 0)
            localPosition = (juce::int64) ((double) seekTo * v->rate / v->sourceRate);

        // La voce parte dall'inizio della battuta scelta (BPM fisso).
        const auto offset = (juce::int64) std::llround ((startBar.load() - 1) * beatsPerBar * 60.0 / bpm * v->rate);
        if (hostRunning)
            localPlaying.store (false);

        const bool local = ! hostRunning && localPlaying.load();
        const auto position = hostRunning ? hostPosition - offset : localPosition;
        player.process (buffer, v->audio, hostRunning || local, position);

        if (local)
        {
            localPosition += buffer.getNumSamples();
            if (localPosition >= v->audio.getNumSamples())
            {
                localPosition = 0;
                localPlaying.store (false);
            }
        }

        const auto shown = hostRunning ? position : localPosition;
        shownPosition.store ((juce::int64) ((double) shown * v->sourceRate / v->rate));
    }

    inUse.store (nullptr);
}

//==============================================================================
void SounDrawProcessor::publish (std::shared_ptr<const Voice> next)
{
    const juce::ScopedLock sl (lock);
    if (voice != nullptr)
        retired.push_back (voice);
    voice = std::move (next);
    current.store (voice.get());
    freeRetired();
}

// Libera le voci vecchie che il thread audio non sta leggendo.
void SounDrawProcessor::freeRetired()
{
    const auto* busy = inUse.load();
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [busy] (const auto& v) { return v.get() != busy; }),
                   retired.end());
}

bool SounDrawProcessor::loadVoice (const juce::File& file)
{
    auto loaded = Voice::load (file, getHostRate());
    if (loaded == nullptr)
        return false;

    {
        const juce::ScopedLock sl (lock);
        // Le regioni appartengono alla voce precedente. Se invece il file risultava
        // mancante e lo si sta ricollegando, restano (quelle che ci stanno).
        if (voice != nullptr && file != voiceFile)
            regions.clear();
        const auto length = (juce::int64) loaded->source.getNumSamples();
        for (auto& r : regions)
            r.end = juce::jmin (r.end, length);
        regions.erase (std::remove_if (regions.begin(), regions.end(),
                                       [] (const Region& r) { return r.end <= r.start; }),
                       regions.end());
        voiceFile = file;
    }
    localPlaying.store (false);
    seekTarget.store (0);
    shownPosition.store (0);
    publish (std::move (loaded));
    markDirty();
    return true;
}

double SounDrawProcessor::getHostRate() const
{
    const juce::ScopedLock sl (lock);
    return hostRate;
}

std::shared_ptr<const Voice> SounDrawProcessor::getVoice() const
{
    const juce::ScopedLock sl (lock);
    return voice;
}

juce::File SounDrawProcessor::getVoiceFile() const
{
    const juce::ScopedLock sl (lock);
    return voiceFile;
}

std::vector<Region> SounDrawProcessor::getRegions() const
{
    const juce::ScopedLock sl (lock);
    return regions;
}

void SounDrawProcessor::setRegions (std::vector<Region> next)
{
    {
        const juce::ScopedLock sl (lock);
        regions = std::move (next);
    }
    markDirty();
}

void SounDrawProcessor::setStartBar (int bar)
{
    startBar.store (juce::jlimit (1, 9999, bar));
    markDirty();
}

void SounDrawProcessor::seek (juce::int64 sourceSample)
{
    seekTarget.store (juce::jmax ((juce::int64) 0, sourceSample));
    shownPosition.store (juce::jmax ((juce::int64) 0, sourceSample));
}

// Avvisa FL che il progetto va salvato e l'editor che deve ridisegnare.
void SounDrawProcessor::markDirty()
{
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    sendChangeMessage();
}

//==============================================================================
void SounDrawProcessor::getStateInformation (juce::MemoryBlock& data)
{
    juce::XmlElement xml ("SounDraw");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("startBar", startBar.load());
    {
        const juce::ScopedLock sl (lock);
        xml.setAttribute ("file", voiceFile.getFullPathName());
        for (const auto& r : regions)
        {
            auto* e = xml.createNewChildElement ("region");
            e->setAttribute ("id", r.id);
            e->setAttribute ("effect", r.effectType);
            e->setAttribute ("start", juce::String (r.start));
            e->setAttribute ("end", juce::String (r.end));
        }
    }
    copyXmlToBinary (xml, data);
}

void SounDrawProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("SounDraw") || xml->getIntAttribute ("version") != 1)
        return;

    std::vector<Region> restored;
    for (const auto* e : xml->getChildWithTagNameIterator ("region"))
    {
        const Region r { e->getIntAttribute ("id"), e->getStringAttribute ("effect"),
                         e->getStringAttribute ("start").getLargeIntValue(),
                         e->getStringAttribute ("end").getLargeIntValue() };
        if (effectTypes.contains (r.effectType) && r.start >= 0 && r.end > r.start)
            restored.push_back (r);
    }

    const auto path = xml->getStringAttribute ("file");
    const juce::File file = juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    auto loaded = file.existsAsFile() ? Voice::load (file, getHostRate()) : nullptr;

    {
        const juce::ScopedLock sl (lock);
        voiceFile = file; // anche se manca: l'editor lo segnala e le regioni restano
        regions = std::move (restored);
    }
    startBar.store (juce::jlimit (1, 9999, xml->getIntAttribute ("startBar", 1)));
    localPlaying.store (false);
    seekTarget.store (0);
    shownPosition.store (0);
    publish (std::move (loaded));
    sendChangeMessage();
}

juce::AudioProcessorEditor* SounDrawProcessor::createEditor()
{
    return new SounDrawEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SounDrawProcessor();
}
