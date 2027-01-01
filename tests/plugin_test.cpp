// Test del plugin senza host. Con un percorso come argomento salva anche lo screenshot.
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>

#include "Engine.h"
#include "PluginEditor.h"
#include "Wav.h"

static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FALLITO riga %d: %s\n", __LINE__, #x); ++failures; } } while (false)

struct Host final : juce::AudioPlayHead
{
    bool playing = false;
    juce::int64 time = 0;
    double bpm = 120.0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (playing);
        info.setTimeInSamples (time);
        info.setBpm (bpm);
        info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }
};

static juce::File saveWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double rate)
{
    CHECK (writeWav (file, audio, rate));
    return file;
}

static juce::AudioBuffer<float> readWav (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    CHECK (reader != nullptr);
    if (reader == nullptr)
        return {};
    juce::AudioBuffer<float> audio ((int) reader->numChannels, (int) reader->lengthInSamples);
    CHECK (reader->read (&audio, 0, audio.getNumSamples(), 0, true, true));
    return audio;
}

// Suona `length` campioni a blocchi; l'ingresso e' silenzio.
static juce::AudioBuffer<float> run (SounDrawProcessor& p, Host& host, int length, int blockSize, int channels = 2)
{
    juce::AudioBuffer<float> out (channels, length);
    out.clear();
    juce::MidiBuffer midi;
    for (int done = 0; done < length; done += blockSize)
    {
        juce::AudioBuffer<float> block (out.getArrayOfWritePointers(), channels, done,
                                        juce::jmin (blockSize, length - done));
        p.processBlock (block, midi);
        if (host.playing)
            host.time += block.getNumSamples();
    }
    return out;
}

static float difference (const juce::AudioBuffer<float>& a, int aStart, const juce::AudioBuffer<float>& b,
                         int bStart, int length)
{
    float peak = 0.0f;
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = 0; i < length; ++i)
            peak = juce::jmax (peak, std::abs (a.getSample (c, aStart + i) - b.getSample (c, bStart + i)));
    return peak;
}

// Passo massimo fra campioni vicini: un click e' un salto.
static float largestStep (const juce::AudioBuffer<float>& a)
{
    float peak = 0.0f;
    for (int i = 1; i < a.getNumSamples(); ++i)
        peak = juce::jmax (peak, std::abs (a.getSample (0, i) - a.getSample (0, i - 1)));
    return peak;
}

// Voce finta: sillabe con armoniche e inviluppo, per i test e lo screenshot.
static juce::AudioBuffer<float> syllables (int length, double rate)
{
    juce::AudioBuffer<float> a (2, length);
    const int word = (int) (rate * 0.5);
    for (int i = 0; i < length; ++i)
    {
        const int inWord = i % word, voiced = word * (2 + (i / word) % 3) / 5;
        const double env = inWord < voiced ? std::sin (3.14159265 * inWord / voiced) : 0.0;
        const double t = i / rate;
        const float s = (float) (env * (0.45 * std::sin (1382.3 * t) + 0.2 * std::sin (2764.6 * t) + 0.1 * std::sin (4146.9 * t)));
        a.setSample (0, i, s);
        a.setSample (1, i, s);
    }
    return a;
}

// Bounce come lo fa il plugin.
static juce::AudioBuffer<float> bounce (const juce::AudioBuffer<float>& dry, double rate,
                                        const std::vector<Region>& regions, double bpm)
{
    return mixdown (dry, renderEffects (dry, rate, rate, regions, bpm));
}

static bool silent (const juce::AudioBuffer<float>& a, int start, int length)
{
    return juce::exactlyEqual (a.getMagnitude (start, length), 0.0f);
}

static void testThrow (double rate)
{
    // Impulso: gli echi cadono esattamente a tempo (1/8 a 120 BPM = 0,25 s).
    juce::AudioBuffer<float> dry (1, (int) rate);
    dry.clear();
    const int hit = 1000, delay = (int) (rate * 0.25);
    dry.setSample (0, hit, 0.5f);
    const auto wet = renderEffects (dry, rate, rate, { { 1, "throw", 0, 4000, 1.0f, 0.5f, 3 } }, 120.0).wet;
    CHECK (silent (wet, 0, hit + delay));
    CHECK (std::abs (wet.getSample (0, hit + delay) - 0.5f) < 1.0e-6f);
    CHECK (wet.getMagnitude (hit + 2 * delay - 2, 400) > 0.05f);
    CHECK (wet.getNumSamples() > (int) rate);                         // la coda va oltre la fine
    CHECK (wet.getMagnitude (wet.getNumSamples() - 16, 16) < 0.001f); // e finisce in silenzio
    const auto outside = renderEffects (dry, rate, rate, { { 1, "throw", 2000, 4000 } }, 120.0);
    CHECK (silent (outside.wet, 0, outside.wet.getNumSamples()));
}

static void testReverse (double rate)
{
    const int second = (int) rate, word = second / 5;
    juce::AudioBuffer<float> dry (2, second * 3);
    dry.clear();
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < word; ++i)
            dry.setSample (c, second * 2 + i, 0.5f * std::sin (0.07f * (float) i + 1.0f));

    // 2 battiti a 120 BPM = 1 s di ingresso, tutto PRIMA dell'attacco.
    auto r = makeRegion (1, "reverse", second * 2, second * 2 + word);
    auto fx = renderEffects (dry, rate, rate, { r }, 120.0);
    CHECK (fx.preRoll == 0);
    CHECK (silent (fx.wet, 0, second));
    CHECK (silent (fx.wet, second * 2, fx.wet.getNumSamples() - second * 2));
    CHECK (fx.wet.getRMSLevel (0, second + second * 3 / 4, second / 4) > 2.0f * fx.wet.getRMSLevel (0, second, second / 4)); // cresce
    CHECK (std::abs (fx.wet.getMagnitude (second, second) - 0.35f) < 0.02f); // 70% del picco della parola
    const auto mixed = mixdown (dry, fx);
    CHECK (juce::exactlyEqual (difference (mixed, second * 2, dry, second * 2, word), 0.0f)); // transiente fermo
    CHECK (largestStep (fx.wet) < 0.1f);

    // Parola a inizio file: serve un anticipo, la voce resta allineata a preRoll.
    juce::AudioBuffer<float> early (2, second);
    for (int c = 0; c < 2; ++c)
        early.copyFrom (c, 0, dry, c, second * 2, second);
    fx = renderEffects (early, rate, rate, { makeRegion (1, "reverse", 0, word) }, 120.0);
    CHECK (fx.preRoll == second);
    CHECK (fx.wet.getNumSamples() == second * 2);
    CHECK (fx.wet.getMagnitude (0, second) > 0.1f);
    CHECK (juce::exactlyEqual (difference (mixdown (early, fx), second, early, 0, word), 0.0f));
}

static void testStutter (double rate)
{
    const int second = (int) rate, step = second / 4; // 1/8 a 120 BPM
    juce::AudioBuffer<float> dry (1, second * 3);
    for (int i = 0; i < dry.getNumSamples(); ++i)
        dry.setSample (0, i, 0.4f * (float) std::sin (0.02 * i + 4.0e-7 * (double) i * i));

    const auto r = makeRegion (1, "stutter", second, second * 2);
    const auto out = bounce (dry, rate, { r }, 120.0);
    CHECK (out.getNumSamples() == dry.getNumSamples());
    CHECK (juce::exactlyEqual (difference (out, 0, dry, 0, second), 0.0f));
    CHECK (juce::exactlyEqual (difference (out, second * 2, dry, second * 2, second), 0.0f));
    CHECK (difference (out, second + step, out, second + 2 * step, step) < 1.0e-6f); // si ripete
    CHECK (difference (out, second + step, dry, second + step, step) > 0.2f);        // e sostituisce la voce
    CHECK (largestStep (out) < largestStep (dry) * 1.2f);                            // senza click
    const float ratio = out.getRMSLevel (0, second, second) / dry.getRMSLevel (0, second, second);
    CHECK (ratio > 0.9f && ratio < 1.1f); // volume compensato

    auto off = r;
    off.mix = 0.0f;
    CHECK (juce::exactlyEqual (difference (bounce (dry, rate, { off }, 120.0), 0, dry, 0, dry.getNumSamples()), 0.0f));
    for (int division = 0; division < 4; ++division)
    {
        auto d = r;
        d.division = division;
        CHECK (largestStep (bounce (dry, rate, { d }, 173.0)) < largestStep (dry) * 1.2f);
    }
}

// Voce forte con effetti sovrapposti: niente clipping, risultato indipendente dall'ordine.
static void testOverlap (double rate)
{
    auto loud = syllables ((int) rate * 3, rate);
    loud.applyGain (0.95f / loud.getMagnitude (0, loud.getNumSamples()));
    const auto second = (juce::int64) rate;
    const std::vector<Region> a { { 1, "throw", 0, second * 2, 1.0f, 0.85f, 4 },
                                  { 2, "throw", second / 2, second * 3, 1.0f, 0.85f, 3 },
                                  { 3, "stutter", second / 2, second * 2, 1.0f, 0.0f, 2 },
                                  { 4, "reverse", second, second * 2, 1.0f, 0.0f, 0 },
                                  { 5, "stutter", second, second * 3, 0.5f, 0.0f, 3 } };
    const std::vector<Region> b (a.rbegin(), a.rend());
    const auto x = bounce (loud, rate, a, 140.0), y = bounce (loud, rate, b, 140.0);
    CHECK (x.getNumSamples() == y.getNumSamples());
    CHECK (juce::exactlyEqual (difference (x, 0, y, 0, x.getNumSamples()), 0.0f));
    CHECK (x.getMagnitude (0, x.getNumSamples()) <= 0.9891f);
    CHECK (largestStep (x) < 0.3f);
}

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                         .getChildFile ("soundraw-test-" + juce::Uuid().toString());
    CHECK (dir.createDirectory().wasOk());

    const double rate = 48000.0;
    for (double r : { 44100.0, 48000.0 })
    {
        testThrow (r);
        testReverse (r);
        testStutter (r);
        testOverlap (r);
    }
    const auto source = syllables (192000, rate);
    const auto wav = saveWav (dir.getChildFile (juce::String::fromUTF8 ("voce perch\xc3\xa9.wav")), source, rate);

    SounDrawProcessor p;
    Host host;
    p.setPlayHead (&host);
    CHECK (p.getLatencySamples() == 0);
    p.prepareToPlay (rate, 512);

    // Senza voce l'ingresso passa invariato.
    {
        juce::AudioBuffer<float> block (2, 512), expected (2, 512);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                block.setSample (c, i, i == 0 ? 1.0f : 0.5f * std::sin (0.03f * (float) (i + c)));
        expected.makeCopyOf (block);
        juce::MidiBuffer midi;
        p.processBlock (block, midi);
        CHECK (juce::exactlyEqual (difference (block, 0, expected, 0, 512), 0.0f));
    }

    CHECK (! p.loadVoice (dir.getChildFile ("manca.wav")));
    CHECK (p.loadVoice (wav));

    // Fermi: silenzio. In play: la voce esce identica al campione, con qualsiasi blocco.
    CHECK (juce::exactlyEqual (run (p, host, 2048, 512).getMagnitude (0, 2048), 0.0f));
    for (int blockSize : { 1, 64, 441, 512, 4096 })
    {
        host.playing = false;
        run (p, host, 1024, 512);
        host.playing = true;
        host.time = 0;
        const auto out = run (p, host, 30000, blockSize);
        CHECK (juce::exactlyEqual (difference (out, 0, source, 0, 30000), 0.0f));
    }

    // Partenza a meta' e salto indietro: nessun click.
    const float natural = largestStep (source);
    host.time = 30100;
    auto out = run (p, host, 4096, 512);
    CHECK (juce::exactlyEqual (difference (out, 1000, source, 31100, 3000), 0.0f));
    CHECK (largestStep (out) < natural * 1.5f);
    host.playing = false;
    out = run (p, host, 2048, 512);
    CHECK (largestStep (out) < natural * 1.5f);
    CHECK (juce::exactlyEqual (out.getMagnitude (300, 1700), 0.0f));

    // Un campione di oscillazione dell'host non genera salti.
    host.playing = true;
    host.time = 0;
    run (p, host, 512, 512);
    host.time += 1;
    out = run (p, host, 512, 512);
    CHECK (juce::exactlyEqual (difference (out, 0, source, 512, 512), 0.0f));
    host.playing = false;
    run (p, host, 1024, 512);

    // Inizio a battuta 2: a 120 BPM sono 96000 campioni.
    p.setStartBar (2);
    host.playing = true;
    host.time = 95000;
    out = run (p, host, 3000, 512);
    CHECK (juce::exactlyEqual (out.getMagnitude (0, 1000), 0.0f));
    CHECK (juce::exactlyEqual (difference (out, 1000, source, 0, 2000), 0.0f));
    host.playing = false;
    run (p, host, 1024, 512);
    p.setStartBar (1);

    // Play locale con FL fermo, dal punto scelto.
    p.seek (48000);
    p.toggleLocalPlay();
    out = run (p, host, 4096, 512);
    CHECK (juce::exactlyEqual (difference (out, 1000, source, 49000, 3000), 0.0f));
    CHECK (p.getPlayPosition() == 52096);
    p.toggleLocalPlay();
    run (p, host, 1024, 512);

    // Uscita mono.
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::mono());
        layout.outputBuses.add (juce::AudioChannelSet::mono());
        CHECK (p.setBusesLayout (layout));
        host.playing = true;
        host.time = 0;
        const auto mono = run (p, host, 4096, 512, 1);
        CHECK (juce::exactlyEqual (difference (mono, 0, source, 0, 4096), 0.0f));
        host.playing = false;
    }

    // Ricampionamento 44.1k -> 48k: l'impulso resta al suo istante.
    {
        juce::AudioBuffer<float> impulse (1, 44100);
        impulse.clear();
        impulse.setSample (0, 22050, 1.0f);
        const auto v = Voice::load (saveWav (dir.getChildFile ("imp.wav"), impulse, 44100.0), rate);
        CHECK (v != nullptr && v->audio.getNumSamples() == 48000);
        int peak = 0;
        for (int i = 1; v != nullptr && i < v->audio.getNumSamples(); ++i)
            if (std::abs (v->audio.getSample (0, i)) > std::abs (v->audio.getSample (0, peak)))
                peak = i;
        CHECK (std::abs (peak - 24000) <= 1);
    }

    // Stato: regioni, file e battuta tornano in una nuova istanza; le istanze sono indipendenti.
    p.setRegions ({ { 1, "throw", 24000, 36000 }, { 2, "reverse", 72000, 100800 }, { 3, "stutter", 120000, 158400 } });
    p.setStartBar (5);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    {
        SounDrawProcessor other;
        CHECK (other.getRegions().empty());
        other.prepareToPlay (rate, 512);
        other.setStateInformation (state.getData(), (int) state.getSize());
        const auto r = other.getRegions();
        CHECK (r.size() == 3 && r[1].effectType == "reverse" && r[1].start == 72000 && r[2].end == 158400);
        CHECK (other.getStartBar() == 5 && other.getVoiceFile() == wav && other.getVoice() != nullptr);
        other.setStateInformation ("rotto", 5);
        CHECK (other.getRegions().size() == 3);

        // Cambio di sample rate: la voce si adegua, le regioni non si spostano.
        other.prepareToPlay (96000.0, 512);
        CHECK (other.getVoice()->audio.getNumSamples() == 384000);
        CHECK (other.getRegions()[0].start == 24000);
    }

    // Il plugin suona esattamente dry + wet del motore, code comprese, e segue il BPM.
    {
        host.playing = false;
        p.setStartBar (1);
        const std::vector<Region> regions { { 1, "throw", 150000, 192000, 0.8f, 0.6f, 1 },
                                            makeRegion (2, "stutter", 96000, 120000) };
        p.setRegions (regions);
        for (double bpm : { 120.0, 90.0 })
        {
            host.playing = false;
            host.bpm = bpm;
            run (p, host, 1024, 512);
            p.updateForTempo();
            const auto expected = bounce (source, rate, regions, bpm);
            CHECK (expected.getNumSamples() > source.getNumSamples() + 48000);
            CHECK (p.getTailLengthSeconds() > 1.0);
            host.playing = true;
            host.time = 0;
            const auto played = run (p, host, expected.getNumSamples(), 512);
            CHECK (juce::exactlyEqual (difference (played, 0, expected, 0, expected.getNumSamples()), 0.0f));
        }

        // Modifica durante il play: passaggio incrociato, nessun click.
        host.time = 180000;
        auto before = run (p, host, 4096, 512);
        p.setRegions ({});
        auto after = run (p, host, 4096, 512);
        CHECK (std::abs (after.getSample (0, 0) - before.getSample (0, 4095)) < 0.2f);
        p.setRegions (regions);
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        SounDrawProcessor other;
        other.prepareToPlay (rate, 512);
        other.setStateInformation (saved.getData(), (int) saved.getSize());
        const auto r = other.getRegions();
        CHECK (r.size() == 2 && juce::exactlyEqual (r[0].mix, 0.8f) && juce::exactlyEqual (r[0].feedback, 0.6f) && r[0].division == 1);
        CHECK (other.getRendered()->audio.getNumSamples() == p.getRendered()->audio.getNumSamples());
        host.playing = false;
        host.bpm = 120.0;
        run (p, host, 1024, 512);
        p.updateForTempo();
    }
    // Reverse sulla prima parola: l'anticipo si sente in FL (da battuta 2) e col play interno.
    {
        const std::vector<Region> regions { makeRegion (1, "reverse", 0, 9600) };
        p.setRegions (regions);
        const auto expected = bounce (source, rate, regions, 120.0);
        const int preRoll = 48000, offset = 96000;
        CHECK (std::abs (p.getCutPreRollSeconds() - 1.0) < 1.0e-9);
        p.setStartBar (2);
        CHECK (juce::exactlyEqual (p.getCutPreRollSeconds(), 0.0));
        host.playing = true;
        host.time = 0;
        const auto played = run (p, host, offset + 20000, 512);
        CHECK (silent (played, 0, offset - preRoll));
        CHECK (played.getMagnitude (offset - preRoll, preRoll) > 0.1f);
        CHECK (juce::exactlyEqual (difference (played, offset - preRoll + 512, expected, 512, preRoll + 19000), 0.0f));
        host.playing = false;
        run (p, host, 1024, 512);
        p.setStartBar (1);
        p.seek (0);
        p.toggleLocalPlay();
        const auto local = run (p, host, preRoll + 9600, 512);
        CHECK (juce::exactlyEqual (difference (local, 512, expected, 512, preRoll + 8000), 0.0f));
        p.toggleLocalPlay();
        run (p, host, 1024, 512);
        p.seek (0);
        run (p, host, 512, 512);
        p.setRegions ({});
    }

    // Export: la clip messa alla battuta indicata suona identica al plugin.
    {
        const std::vector<Region> regions { makeRegion (1, "reverse", 0, 9600),
                                            { 2, "throw", 168000, 192000, 0.8f, 0.6f, 1 } };
        p.setRegions (regions);
        const auto exportDir = dir.getChildFile ("export");
        const int bar = 96000, preRoll = 48000;

        // { battuta della voce, battuta della clip, battuta effettiva della voce }
        for (const auto& c : { std::array<int, 3> { 3, 2, 3 }, std::array<int, 3> { 1, 1, 2 } })
        {
            p.setStartBar (c[0]);
            const auto result = p.exportAudio (false, exportDir);
            CHECK (result.bar == c[1] && result.voiceBar == c[2]);
            const auto clip = readWav (result.file);
            const int clipStart = (result.bar - 1) * bar;
            const int padding = (result.voiceBar - result.bar) * bar - preRoll;
            CHECK (clip.getNumSamples() == padding + p.getRendered()->audio.getNumSamples());

            p.setStartBar (result.voiceBar);
            host.playing = false;
            run (p, host, 1024, 512);
            host.playing = true;
            host.time = clipStart;
            const auto played = run (p, host, clip.getNumSamples(), 512);
            CHECK (juce::exactlyEqual (difference (played, 512, clip, 512, clip.getNumSamples() - 512), 0.0f));
            host.playing = false;
            run (p, host, 1024, 512);

            // Solo effetti + voce originale = bounce (senza Stutter).
            p.setStartBar (c[0]);
            const auto wetResult = p.exportAudio (true, exportDir);
            auto sum = readWav (wetResult.file);
            CHECK (sum.getNumSamples() == clip.getNumSamples());
            for (int ch = 0; ch < 2; ++ch)
                sum.addFrom (ch, padding + preRoll, source, ch, 0, source.getNumSamples());
            CHECK (difference (sum, 0, clip, 0, clip.getNumSamples()) < 1.0e-6f);

            // Un secondo export non sovrascrive il primo.
            const auto again = p.exportAudio (false, exportDir);
            CHECK (again.file != result.file && result.file.existsAsFile() && again.file.existsAsFile());
        }
        CHECK (SounDrawProcessor().exportAudio (false, exportDir).file == juce::File());
    }
    p.setRegions ({ { 1, "throw", 24000, 36000 }, { 2, "reverse", 72000, 100800 }, { 3, "stutter", 120000, 158400 } });
    p.setStartBar (5);

    // File sparito: le regioni non si perdono.
    CHECK (wav.moveFileTo (dir.getChildFile ("spostata.wav")));
    {
        SounDrawProcessor other;
        other.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (other.getVoice() == nullptr && other.getRegions().size() == 3);
        // Ricollegato da un altro percorso: le regioni restano.
        other.prepareToPlay (rate, 512);
        CHECK (other.loadVoice (dir.getChildFile ("spostata.wav")) && other.getRegions().size() == 3);
        // Un file diverso le azzera.
        CHECK (other.loadVoice (dir.getChildFile ("imp.wav")) && other.getRegions().empty());
    }
    CHECK (dir.getChildFile ("spostata.wav").moveFileTo (wav));

    // Editor: disegno di una regione col mouse e screenshot.
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());
        CHECK (editor != nullptr);
        Waveform* wave = nullptr;
        for (auto* child : editor->getChildren())
            if (auto* w = dynamic_cast<Waveform*> (child))
                wave = w;
        CHECK (wave != nullptr);

        auto event = [wave] (int x, int downX, bool right = false)
        {
            const juce::ModifierKeys mods (right ? juce::ModifierKeys::rightButtonModifier
                                                 : juce::ModifierKeys::leftButtonModifier);
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(),
                                     { (float) x, 100.0f }, mods, 1.0f, 0, 0, 0, 0, wave, wave, now,
                                     { (float) downX, 100.0f }, now, 1, x != downX);
        };
        const int w = wave->getWidth();
        const int x0 = w * 85 / 100, x1 = w * 95 / 100; // zona libera
        wave->mouseDown (event (x0, x0));
        wave->mouseDrag (event (x1, x0));
        wave->mouseUp (event (x1, x0));
        auto r = p.getRegions();
        CHECK (r.size() == 4 && r[3].effectType == "throw" && std::abs (r[3].start - 163200) < 300);

        const int middle = (x0 + x1) / 2, shift = w / 40;
        wave->mouseDown (event (middle, middle));
        wave->mouseDrag (event (middle + shift, middle));
        wave->mouseUp (event (middle + shift, middle));
        r = p.getRegions();
        CHECK (r.size() == 4 && std::abs (r[3].start - 168000) < 600 && std::abs (r[3].end - r[3].start - 19200) < 600);

        wave->mouseDown (event (middle + shift, middle + shift, true));
        CHECK (p.getRegions().size() == 3);

        if (argc > 1)
        {
            // Seleziona il Throw per mostrare eco e controlli.
            wave->mouseDown (event (w * 15 / 100, w * 15 / 100));
            wave->mouseUp (event (w * 15 / 100, w * 15 / 100));
            p.seek (60000);
            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
            juce::FileOutputStream stream (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
            CHECK (stream.openedOk() && stream.setPosition (0) && stream.truncate().wasOk()
                   && juce::PNGImageFormat().writeImageToStream (image, stream));
        }
    }

    dir.deleteRecursively();
    std::printf (failures == 0 ? "Tutti i test OK\n" : "%d controlli falliti\n", failures);
    return failures == 0 ? 0 : 1;
}
