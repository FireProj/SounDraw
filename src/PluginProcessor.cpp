#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Wav.h"

SounDrawProcessor::SounDrawProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    startTimerHz (10);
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
        rebuild (Voice::resample (*v, sampleRate));
    }
}

void SounDrawProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    // Hazard pointer: "held" protegge l'audio del blocco precedente, "acquiring" il nuovo.
    const auto* previous = held.load();
    const Rendered* now = nullptr;
    do
    {
        now = current.load();
        acquiring.store (now);
    } while (now != current.load());

    bool hostRunning = false;
    juce::int64 hostPosition = 0;
    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
        {
            if (const auto b = info->getBpm())
                if (*b > 0)
                    hostBpm.store (*b);
            if (const auto s = info->getTimeSignature())
                hostBeatsPerBar.store (4.0 * s->numerator / juce::jmax (1, s->denominator));
            if (const auto t = info->getTimeInSamples())
            {
                hostRunning = info->getIsPlaying();
                hostPosition = *t;
            }
        }
    hostPlaying.store (hostRunning);

    if (now != nullptr)
    {
        const auto& v = *now->voice;
        const auto seekTo = seekTarget.exchange (-1);
        if (seekTo >= 0)
            localPosition = (juce::int64) ((double) seekTo * v.rate / v.sourceRate);

        // La voce parte dall'inizio della battuta scelta (BPM fisso).
        const auto offset = (juce::int64) std::llround ((startBar.load() - 1) * hostBeatsPerBar.load() * 60.0 / hostBpm.load() * v.rate);
        if (hostRunning)
            localPlaying.store (false);

        const bool local = ! hostRunning && localPlaying.load();
        const int preRoll = now->effects.preRoll;
        // Dall'inizio, il play interno fa sentire anche l'ingresso anticipato.
        if (local && ! wasLocal && localPosition == 0)
            localPosition = -preRoll;
        wasLocal = local;
        const auto position = hostRunning ? hostPosition - offset : localPosition;
        Clip old;
        if (previous != nullptr && previous != now)
            old = { &previous->audio, previous->effects.preRoll };
        player.process (buffer, { &now->audio, preRoll }, hostRunning || local, position, old);

        if (local)
        {
            localPosition += buffer.getNumSamples();
            if (localPosition >= now->audio.getNumSamples() - preRoll)
            {
                localPosition = 0;
                localPlaying.store (false);
            }
        }

        const auto shown = hostRunning ? position : localPosition;
        shownPosition.store ((juce::int64) ((double) shown * v.sourceRate / v.rate));
    }

    held.store (now);
    acquiring.store (nullptr);
}

//==============================================================================
// Ricalcola l'audio da suonare. Mai dal thread audio.
void SounDrawProcessor::rebuild (std::shared_ptr<const Voice> voice)
{
    const juce::ScopedLock sl (lock);
    renderedBpm = hostBpm.load();

    std::shared_ptr<Rendered> next;
    double tail = 0.0;
    if (voice != nullptr)
    {
        next = std::make_shared<Rendered>();
        next->voice = voice;
        next->effects = renderEffects (voice->audio, voice->rate, voice->sourceRate, regions, renderedBpm);
        next->audio = mixdown (voice->audio, next->effects);
        tail = (next->audio.getNumSamples() - next->effects.preRoll - voice->audio.getNumSamples()) / voice->rate;
    }
    tailSeconds.store (tail);

    if (rendered != nullptr)
        retired.push_back (rendered);
    rendered = std::move (next);
    current.store (rendered.get());
    freeRetired();
}

// Libera l'audio vecchio che il thread audio non sta leggendo.
void SounDrawProcessor::freeRetired()
{
    // L'ordine conta: prima "acquiring", poi "held".
    const auto* a = acquiring.load();
    const auto* b = held.load();
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [a, b] (const auto& r) { return r.get() != a && r.get() != b; }),
                   retired.end());
}

double SounDrawProcessor::getCutPreRollSeconds() const
{
    const auto r = getRendered();
    if (r == nullptr)
        return 0.0;
    const double offset = (startBar.load() - 1) * hostBeatsPerBar.load() * 60.0 / hostBpm.load();
    return juce::jmax (0.0, r->effects.preRoll / r->voice->rate - offset);
}

Export SounDrawProcessor::exportAudio (bool wetOnly, const juce::File& folder)
{
    updateForTempo();
    const auto r = getRendered();
    if (r == nullptr || folder.createDirectory().failed())
        return {};

    // Stessi arrotondamenti del play: la clip combacia col plugin al campione.
    const double rate = r->voice->rate, barLength = hostBeatsPerBar.load() * 60.0 / hostBpm.load() * rate;
    const auto barStart = [barLength] (int bar) { return (juce::int64) std::llround ((bar - 1) * barLength); };
    const int preRoll = r->effects.preRoll, voiceStart = startBar.load();
    const int leadBars = (int) std::ceil (preRoll / barLength - 1.0e-9);

    Export result;
    result.bar = juce::jmax (1, voiceStart - leadBars);
    result.voiceBar = juce::jmax (voiceStart, result.bar + leadBars);
    const int padding = (int) (barStart (result.voiceBar) - barStart (result.bar) - preRoll);

    const auto& source = wetOnly ? r->effects.wet : r->audio;
    juce::AudioBuffer<float> out (source.getNumChannels(), padding + source.getNumSamples());
    out.clear();
    for (int c = 0; c < out.getNumChannels(); ++c)
        out.copyFrom (c, padding, source, c, 0, source.getNumSamples());

    const auto name = juce::File::createLegalFileName (getVoiceFile().getFileNameWithoutExtension()
                                                       + (wetOnly ? " effetti" : " bounce")
                                                       + " battuta " + juce::String (result.bar));
    // Mai sovrascrivere: la playlist di FL punta ai file gia' esportati.
    const auto file = folder.getChildFile (name + ".wav").getNonexistentSibling();
    if (writeWav (file, out, rate))
        result.file = file;
    return result;
}

void SounDrawProcessor::updateForTempo()
{
    {
        const juce::ScopedLock sl (lock);
        if (juce::exactlyEqual (renderedBpm, hostBpm.load()))
            return;
        rebuild (getVoice());
    }
    sendChangeMessage();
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
        if (rendered != nullptr && file != voiceFile)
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
    rebuild (std::move (loaded));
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
    return rendered != nullptr ? rendered->voice : nullptr;
}

std::shared_ptr<const Rendered> SounDrawProcessor::getRendered() const
{
    const juce::ScopedLock sl (lock);
    return rendered;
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
        rebuild (getVoice());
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
    xml.setAttribute ("bpm", hostBpm.load());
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
            e->setAttribute ("mix", r.mix);
            e->setAttribute ("feedback", r.feedback);
            e->setAttribute ("division", r.division);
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
        const auto defaults = makeRegion (0, e->getStringAttribute ("effect"));
        const auto r = sanitised ({ e->getIntAttribute ("id"), e->getStringAttribute ("effect"),
                                    e->getStringAttribute ("start").getLargeIntValue(),
                                    e->getStringAttribute ("end").getLargeIntValue(),
                                    (float) e->getDoubleAttribute ("mix", defaults.mix),
                                    (float) e->getDoubleAttribute ("feedback", defaults.feedback),
                                    e->getIntAttribute ("division", defaults.division) });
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
    // Il BPM salvato permette di calcolare le code prima che FL suoni.
    hostBpm.store (juce::jlimit (20.0, 999.0, xml->getDoubleAttribute ("bpm", 120.0)));
    rebuild (std::move (loaded));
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
