#include "Waveform.h"

static juce::Colour colourFor (const juce::String& effect)
{
    if (effect == "throw")   return juce::Colour (0xffe8a33d);
    if (effect == "reverse") return juce::Colour (0xff4fb286);
    return juce::Colour (0xffd9605a);
}

// Minimo e massimo per colonna di audio[offset + i] * gain[i], per i < total.
static std::vector<juce::Range<float>> columns (const juce::AudioBuffer<float>& audio, int offset,
                                                const float* gain, int total, int width)
{
    std::vector<juce::Range<float>> result;
    for (int x = 0; x < width; ++x)
    {
        const int from = (int) ((juce::int64) total * x / width);
        const int to = juce::jmin (total, juce::jmax (from + 1, (int) ((juce::int64) total * (x + 1) / width)));
        juce::Range<float> range;
        for (int c = 0; c < audio.getNumChannels(); ++c)
            for (int i = from; i < to; ++i)
                range = range.getUnionWith (audio.getSample (c, offset + i) * (gain != nullptr ? gain[i] : 1.0f));
        result.push_back (range);
    }
    return result;
}

void Waveform::refresh()
{
    const auto rendered = processor.getRendered();
    voice = rendered != nullptr ? rendered->voice : nullptr;
    regions = processor.getRegions();
    peaks.clear();
    wetPeaks.clear();
    if (rendered != nullptr)
    {
        const auto& dry = voice->audio;
        const int width = juce::jmax (1, getWidth());
        const auto& fx = rendered->effects;
        peaks = columns (dry, 0, fx.dryGain.data(), dry.getNumSamples(), width);
        wetPeaks = columns (fx.wet, fx.preRoll, nullptr, dry.getNumSamples(), width);
    }
    if (getSelected() == nullptr)
        selected = 0;
    if (onSelectionChange != nullptr)
        onSelectionChange();
    repaint();
}

const Region* Waveform::getSelected() const
{
    for (const auto& r : regions)
        if (r.id == selected)
            return &r;
    return nullptr;
}

void Waveform::updateSelected (const std::function<void (Region&)>& change)
{
    for (auto& r : regions)
        if (r.id == selected)
        {
            change (r);
            processor.setRegions (regions);
            break;
        }
}

juce::int64 Waveform::length() const { return voice != nullptr ? voice->source.getNumSamples() : 0; }

juce::int64 Waveform::toSample (int x) const
{
    return juce::jlimit ((juce::int64) 0, length(), (juce::int64) std::llround ((double) x / getWidth() * (double) length()));
}

float Waveform::toX (juce::int64 sample) const
{
    return length() > 0 ? (float) ((double) sample / (double) length() * getWidth()) : 0.0f;
}

// L'ultima regione disegnata sta sopra.
int Waveform::indexAt (int x) const
{
    for (int i = (int) regions.size() - 1; i >= 0; --i)
        if ((float) x >= toX (regions[(size_t) i].start) - edge / 2 && (float) x <= toX (regions[(size_t) i].end) + edge / 2)
            return i;
    return -1;
}

void Waveform::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff141414));
    g.setColour (juce::Colour (0xff2c2c2c));
    g.fillRect (0, 0, getWidth(), ruler);

    if (voice == nullptr)
    {
        g.setColour (juce::Colours::white);
        const auto file = processor.getVoiceFile();
        g.drawText (file == juce::File() ? juce::String ("Carica una voce o trascina qui un file WAV, AIFF o FLAC")
                                         : "File non trovato o non leggibile: " + file.getFullPathName(),
                    getLocalBounds(), juce::Justification::centred);
        return;
    }

    const float middle = ruler + (float) (getHeight() - ruler) / 2.0f;
    const float scale = (float) (getHeight() - ruler) / 2.0f - 4.0f;
    const auto draw = [&] (const std::vector<juce::Range<float>>& columnsToDraw, juce::Colour colour, float minimum)
    {
        g.setColour (colour);
        for (size_t x = 0; x < columnsToDraw.size(); ++x)
        {
            const float top = middle - juce::jlimit (-1.0f, 1.0f, columnsToDraw[x].getEnd()) * scale;
            const float bottom = middle - juce::jlimit (-1.0f, 1.0f, columnsToDraw[x].getStart()) * scale;
            if (bottom - top >= minimum)
                g.drawVerticalLine ((int) x, top, juce::jmax (bottom, top + 1.0f));
        }
    };
    draw (peaks, juce::Colour (0xffd0d0d0), 0.0f);
    draw (wetPeaks, juce::Colour (0xc0e8a33d), 1.0f); // effetti

    for (const auto& r : regions)
    {
        const juce::Rectangle<float> box (toX (r.start), (float) ruler, juce::jmax (2.0f, toX (r.end) - toX (r.start)),
                                          (float) (getHeight() - ruler));
        const auto colour = colourFor (r.effectType);
        g.setColour (colour.withAlpha (0.28f));
        g.fillRect (box);
        g.setColour (r.id == selected ? juce::Colours::white : colour);
        g.drawRect (box, r.id == selected ? 2.0f : 1.0f);
        g.setColour (juce::Colours::white);
        g.drawText (r.effectType.substring (0, 1).toUpperCase() + r.effectType.substring (1),
                    box.reduced (4.0f, 3.0f), juce::Justification::topLeft, false);
    }

    g.setColour (juce::Colours::white);
    g.fillRect (toX (processor.getPlayPosition()), 0.0f, 1.5f, (float) getHeight());
}

void Waveform::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    if (voice == nullptr)
        return;

    anchor = toSample (e.x);
    if (e.y < ruler)
    {
        drag = Drag::seek;
        processor.seek (anchor);
        return;
    }

    const int i = e.mods.isShiftDown() ? -1 : indexAt (e.x);
    if (i < 0)
    {
        selected = 0;
        if (! e.mods.isPopupMenu())
            drag = Drag::create;
    }
    else
    {
        original = regions[(size_t) i];
        selected = original.id;
        if (e.mods.isPopupMenu())
            return deleteSelected();
        drag = std::abs ((float) e.x - toX (original.start)) <= edge ? Drag::left
             : std::abs ((float) e.x - toX (original.end)) <= edge ? Drag::right
                                                                   : Drag::move;
    }
    if (onSelectionChange != nullptr)
        onSelectionChange();
    repaint();
}

void Waveform::mouseDrag (const juce::MouseEvent& e)
{
    const auto now = toSample (e.x);
    if (drag == Drag::seek)
        return processor.seek (now);
    if (drag == Drag::none || voice == nullptr)
        return;

    if (drag == Drag::create)
    {
        if (e.getDistanceFromDragStart() < 3)
            return;
        if (selected == 0)
        {
            for (const auto& r : regions)
                selected = juce::jmax (selected, r.id);
            regions.push_back (makeRegion (++selected, newEffect));
        }
    }

    for (auto& r : regions)
    {
        if (r.id != selected)
            continue;
        const auto minimum = (juce::int64) (voice->sourceRate * 0.01); // 10 ms
        if (drag == Drag::create)
        {
            r.start = juce::jmin (anchor, now);
            r.end = juce::jmin (length(), juce::jmax (juce::jmax (anchor, now), r.start + minimum));
        }
        else if (drag == Drag::move)
        {
            const auto size = original.end - original.start;
            r.start = juce::jlimit ((juce::int64) 0, juce::jmax ((juce::int64) 0, length() - size),
                                    original.start + now - anchor);
            r.end = r.start + size;
        }
        else if (drag == Drag::left)
            r.start = juce::jlimit ((juce::int64) 0, juce::jmax ((juce::int64) 0, r.end - minimum), now);
        else
            r.end = juce::jlimit (r.start + minimum, juce::jmax (r.start + minimum, length()), now);
    }
    repaint();
}

void Waveform::mouseUp (const juce::MouseEvent&)
{
    if (drag != Drag::none && drag != Drag::seek)
        processor.setRegions (regions);
    drag = Drag::none;
}

void Waveform::deleteSelected()
{
    regions.erase (std::remove_if (regions.begin(), regions.end(),
                                   [this] (const Region& r) { return r.id == selected; }),
                   regions.end());
    selected = 0;
    processor.setRegions (regions);
    if (onSelectionChange != nullptr)
        onSelectionChange();
    repaint();
}
