#pragma once
#include "Waveform.h"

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

    SounDrawProcessor& processor;
    juce::TextButton openButton { "Carica voce" }, playButton { "Play" }, deleteButton { "Cancella" };
    juce::ComboBox effect;
    juce::Label barLabel { {}, "Inizio a battuta" }, bar, status;
    juce::Label divisionLabel { {}, "Tempo eco" }, feedbackLabel { {}, "Ripetizioni" }, mixLabel { {}, "Volume eco" };
    juce::ComboBox division;
    juce::Slider feedback, mix;
    Waveform waveform;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SounDrawEditor)
};
