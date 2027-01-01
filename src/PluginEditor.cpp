#include "PluginEditor.h"

SounDrawEditor::SounDrawEditor (SounDrawProcessor& p)
    : AudioProcessorEditor (p), processor (p), waveform (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &openButton, &playButton, &effect, &deleteButton,
                                                            &barLabel, &bar, &waveform, &status,
                                                            &bounceButton, &wetButton })
        addAndMakeVisible (c);

    bounceButton.create = [this] { return exportFile (false); };
    wetButton.create = [this] { return exportFile (true); };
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

    for (auto* c : std::initializer_list<juce::Component*> { &divisionLabel, &division, &feedbackLabel, &feedback,
                                                            &mixLabel, &mix })
        addChildComponent (c);
    division.onChange = [this]
    {
        waveform.updateSelected ([this] (Region& r) { r.division = division.getSelectedItemIndex(); });
    };
    for (auto* slider : { &feedback, &mix })
    {
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 22);
        slider->setTextValueSuffix (" %");
        slider->setChangeNotificationOnlyOnRelease (true);
    }
    feedback.setRange (0.0, 85.0, 1.0);
    mix.setRange (0.0, 100.0, 1.0);
    feedback.onValueChange = [this]
    {
        waveform.updateSelected ([this] (Region& r) { r.feedback = (float) feedback.getValue() / 100.0f; });
    };
    mix.onValueChange = [this]
    {
        waveform.updateSelected ([this] (Region& r) { r.mix = (float) mix.getValue() / 100.0f; });
    };
    waveform.onSelectionChange = [this] { showSelected(); };

    processor.addChangeListener (this);
    setWantsKeyboardFocus (true);
    setSize (900, 420);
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
    auto bottom = area.removeFromBottom (28);
    wetButton.setBounds (bottom.removeFromRight (140));
    bottom.removeFromRight (8);
    bounceButton.setBounds (bottom.removeFromRight (140));
    status.setBounds (bottom);
    area.removeFromBottom (6);
    auto parameters = area.removeFromBottom (28);
    divisionLabel.setBounds (parameters.removeFromLeft (90));
    division.setBounds (parameters.removeFromLeft (130));
    parameters.removeFromLeft (16);
    feedbackLabel.setBounds (parameters.removeFromLeft (95));
    feedback.setBounds (parameters.removeFromLeft (200));
    parameters.removeFromLeft (16);
    mixLabel.setBounds (parameters.removeFromLeft (95));
    mix.setBounds (parameters.removeFromLeft (200));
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
    auto text = processor.getVoice() != nullptr ? file.getFileName() : juce::String ("Nessuna voce caricata");
    if (const double cut = processor.getCutPreRollSeconds(); cut > 0.001)
        text << "  -  il Reverse inizia " << juce::String (cut, 2) << " s prima del progetto: alza \"Inizio a battuta\"";
    status.setText (text, juce::dontSendNotification);
    bounceButton.setEnabled (processor.getVoice() != nullptr);
    wetButton.setEnabled (processor.getVoice() != nullptr);
    waveform.refresh();
}

juce::File SounDrawEditor::exportFile (bool wetOnly)
{
    const auto result = processor.exportAudio (
        wetOnly, juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("SounDraw"));
    if (result.file == juce::File())
    {
        status.setText ("Esportazione fallita: controlla la cartella Documenti", juce::dontSendNotification);
        return {};
    }

    juce::String text = "Metti la clip a battuta " + juce::String (result.bar) + " e disattiva SounDraw";
    if (result.voiceBar != processor.getStartBar())
        text << " (la voce entra a battuta " << result.voiceBar << ")";
    const auto regions = processor.getRegions();
    if (wetOnly && std::any_of (regions.begin(), regions.end(), [] (const Region& r) { return r.effectType == "stutter"; }))
        text << ". Stutter: taglia la voce originale in quei punti";
    status.setText (text, juce::dontSendNotification);
    return result.file;
}

// Controlli della regione selezionata, con i nomi adatti al suo effetto.
void SounDrawEditor::showSelected()
{
    const auto* r = waveform.getSelected();
    const bool echo = r != nullptr && r->effectType == "throw";
    for (auto* c : std::initializer_list<juce::Component*> { &divisionLabel, &division, &mixLabel, &mix })
        c->setVisible (r != nullptr);
    feedbackLabel.setVisible (echo);
    feedback.setVisible (echo);
    if (r == nullptr)
        return;
    const bool reverse = r->effectType == "reverse", stutter = r->effectType == "stutter";
    divisionLabel.setText (reverse ? "Ingresso" : stutter ? "Passo" : "Tempo eco", juce::dontSendNotification);
    mixLabel.setText (echo ? "Volume eco" : stutter ? "Mix" : "Volume", juce::dontSendNotification);
    division.clear (juce::dontSendNotification);
    division.addItemList (choicesFor (r->effectType), 1);
    division.setSelectedItemIndex (r->division, juce::dontSendNotification);
    feedback.setValue (r->feedback * 100.0f, juce::dontSendNotification);
    mix.setValue (r->mix * 100.0f, juce::dontSendNotification);
}

void SounDrawEditor::timerCallback()
{
    playButton.setButtonText (processor.isPlaying() ? "Stop" : "Play");
    playButton.setEnabled (! processor.isHostPlaying()); // con FL in play comanda FL
    waveform.repaint();
}
