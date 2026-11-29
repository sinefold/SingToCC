#include "PluginEditor.h"

SingToCCAudioProcessorEditor::SingToCCAudioProcessorEditor(SingToCCAudioProcessor& processor)
    : AudioProcessorEditor(&processor), processorRef(processor)
{
    setSize(360, 420);
}

SingToCCAudioProcessorEditor::~SingToCCAudioProcessorEditor() = default;

void SingToCCAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1e1e22));
}

void SingToCCAudioProcessorEditor::resized() {}
