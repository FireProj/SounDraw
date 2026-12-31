#pragma once
#include "PluginProcessor.h"

// Forma d'onda con le regioni. Trascina sul vuoto (o con Shift) per disegnare,
// trascina una regione per spostarla, i bordi per ridimensionarla,
// tasto destro per cancellarla. La striscia in alto sposta il cursore.
class Waveform final : public juce::Component
{
public:
    explicit Waveform (SounDrawProcessor& p) : processor (p) {}

    juce::String newEffect = effectTypes[0];
    void refresh();           // dopo un cambio di voce o regioni
    void deleteSelected();
    const Region* getSelected() const;
    void updateSelected (const std::function<void (Region&)>&);
    std::function<void()> onSelectionChange;

    void paint (juce::Graphics&) override;
    void resized() override { refresh(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    enum class Drag { none, create, move, left, right, seek };
    static constexpr int ruler = 18, edge = 6;

    juce::int64 length() const;
    juce::int64 toSample (int x) const;
    float toX (juce::int64 sample) const;
    int indexAt (int x) const;

    SounDrawProcessor& processor;
    std::shared_ptr<const Voice> voice;
    std::vector<Region> regions;
    std::vector<juce::Range<float>> peaks, wetPeaks;
    Drag drag = Drag::none;
    int selected = 0;
    juce::int64 anchor = 0;
    Region original;
};
