#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

class SingToCCAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SingToCCAudioProcessorEditor(SingToCCAudioProcessor& processor);
    ~SingToCCAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    SingToCCAudioProcessor& processorRef;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SingToCCAudioProcessorEditor)
};
