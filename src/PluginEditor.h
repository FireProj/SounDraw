#pragma once
#include "Waveform.h"

// Trascinato nella playlist esporta e consegna il file; con un clic lo mostra nella cartella.
class ExportButton final : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    std::function<juce::File()> create;

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = false;
        juce::TextButton::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged || ! isEnabled() || e.getDistanceFromDragStart() < 6)
            return;
        dragged = true;
        const auto file = create();
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
        setState (buttonNormal);
    }

    void clicked() override
    {
        if (dragged)
            return;
        const auto file = create();
        if (file.existsAsFile())
            file.revealToUser();
    }

private:
    bool dragged = false;
};

class SounDrawEditor final : public juce::AudioProcessorEditor,
                             public juce::FileDragAndDropTarget,
                             private juce::ChangeListener,
                             private juce::Timer
{
public:
    explicit SounDrawEditor (SounDrawProcessor&);
    ~SounDrawEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void chooseFile();
    void load (const juce::File&);
    void showSelected();
    juce::File exportFile (bool wetOnly);

    SounDrawProcessor& processor;
    juce::TextButton openButton { "Carica voce" }, playButton { "Play" }, deleteButton { "Cancella" };
    juce::ComboBox effect;
    juce::Label barLabel { {}, "Inizio a battuta" }, bar, status;
    juce::Label divisionLabel { {}, "Tempo eco" }, feedbackLabel { {}, "Ripetizioni" }, mixLabel { {}, "Volume eco" };
    juce::ComboBox division;
    juce::Slider feedback, mix;
    ExportButton bounceButton { "Trascina Bounce" }, wetButton { "Trascina Effetti" };
    Waveform waveform;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SounDrawEditor)
};
