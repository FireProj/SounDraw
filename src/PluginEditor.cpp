#include "PluginEditor.h"

SounDrawEditor::SounDrawEditor (SounDrawProcessor& p)
    : AudioProcessorEditor (p), processor (p), waveform (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &openButton, &playButton, &effect, &deleteButton,
                                                            &barLabel, &bar, &waveform, &status })
        addAndMakeVisible (c);

    openButton.onClick = [this] { chooseFile(); };
    playButton.onClick = [this] { processor.toggleLocalPlay(); };
    deleteButton.onClick = [this] { waveform.deleteSelected(); };

    effect.addItemList ({ "Throw", "Reverse", "Stutter" }, 1);
    effect.setSelectedItemIndex (0, juce::dontSendNotification);
    effect.onChange = [this] { waveform.newEffect = effectTypes[effect.getSelectedItemIndex()]; };

    bar.setEditable (true);
    bar.setColour (juce::Label::outlineColourId, juce::Colours::grey);
    bar.onTextChange = [this]
    {
        processor.setStartBar (bar.getText().getIntValue());
        bar.setText (juce::String (processor.getStartBar()), juce::dontSendNotification);
    };

    processor.addChangeListener (this);
    setWantsKeyboardFocus (true);
    setSize (900, 380);
    changeListenerCallback (nullptr);
    startTimerHz (30);
}

SounDrawEditor::~SounDrawEditor()
{
    processor.removeChangeListener (this);
}

void SounDrawEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e1e1e));
}

void SounDrawEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto top = area.removeFromTop (28);
    openButton.setBounds (top.removeFromLeft (110));
    top.removeFromLeft (8);
    playButton.setBounds (top.removeFromLeft (70));
    top.removeFromLeft (24);
    effect.setBounds (top.removeFromLeft (120));
    top.removeFromLeft (8);
    deleteButton.setBounds (top.removeFromLeft (90));
    bar.setBounds (top.removeFromRight (60));
    barLabel.setBounds (top.removeFromRight (120));
    status.setBounds (area.removeFromBottom (24));
    area.removeFromTop (10);
    area.removeFromBottom (6);
    waveform.setBounds (area);
}

bool SounDrawEditor::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::deleteKey && key != juce::KeyPress::backspaceKey)
        return false;
    waveform.deleteSelected();
    return true;
}

void SounDrawEditor::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty())
        load (juce::File (files[0]));
}

void SounDrawEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Carica la traccia vocale", processor.getVoiceFile(),
                                                   "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile())
                                  load (fc.getResult());
                          });
}

void SounDrawEditor::load (const juce::File& file)
{
    if (! processor.loadVoice (file))
        status.setText ("Non riesco a leggere " + file.getFileName(), juce::dontSendNotification);
}

void SounDrawEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    bar.setText (juce::String (processor.getStartBar()), juce::dontSendNotification);
    const auto file = processor.getVoiceFile();
    status.setText (processor.getVoice() != nullptr
                        ? file.getFileName() + "  -  le regioni non cambiano ancora il suono (fase 3)"
                        : juce::String ("Nessuna voce caricata"),
                    juce::dontSendNotification);
    waveform.refresh();
}

void SounDrawEditor::timerCallback()
{
    playButton.setButtonText (processor.isPlaying() ? "Stop" : "Play");
    playButton.setEnabled (! processor.isHostPlaying()); // con FL in play comanda FL
    waveform.repaint();
}
