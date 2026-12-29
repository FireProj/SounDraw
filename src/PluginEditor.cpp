#include "PluginEditor.h"

SounDrawEditor::SounDrawEditor (SounDrawProcessor& p) : AudioProcessorEditor (p)
{
    setSize (720, 360);
}

void SounDrawEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e1e1e));

    auto area = getLocalBounds().reduced (24);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (28.0f));
    g.drawText ("SounDraw " JucePlugin_VersionString, area.removeFromTop (36), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (16.0f));
    g.drawText (juce::String::fromUTF8 ("Fase 1: plugin vuoto. L'audio passa invariato."),
                area.removeFromTop (28), juce::Justification::centredLeft);
}
