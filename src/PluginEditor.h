#pragma once
#include "PluginProcessor.h"

class SounDrawEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SounDrawEditor (SounDrawProcessor&);
    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SounDrawEditor)
};
