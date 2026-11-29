#include "PluginProcessor.h"
#include "PluginEditor.h"

SingToCCAudioProcessor::SingToCCAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
}

SingToCCAudioProcessor::~SingToCCAudioProcessor() = default;

void SingToCCAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(sampleRate, samplesPerBlock);
}

void SingToCCAudioProcessor::releaseResources() {}

void SingToCCAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiBuffer)
{
    // Analysis-only (spec constraint): never modify audio, never drop it either.
    juce::ignoreUnused(buffer, midiBuffer);
}

juce::AudioProcessorEditor* SingToCCAudioProcessor::createEditor()
{
    return new SingToCCAudioProcessorEditor(*this);
}

bool SingToCCAudioProcessor::hasEditor() const { return true; }

const juce::String SingToCCAudioProcessor::getName() const { return JucePlugin_Name; }

bool SingToCCAudioProcessor::acceptsMidi() const { return false; }

// The plugin emits the baked curve as legacy MIDI CC out events (spec).
bool SingToCCAudioProcessor::producesMidi() const { return true; }

bool SingToCCAudioProcessor::isMidiEffect() const { return false; }

double SingToCCAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int SingToCCAudioProcessor::getNumPrograms() { return 1; }

int SingToCCAudioProcessor::getCurrentProgram() { return 0; }

void SingToCCAudioProcessor::setCurrentProgram(int index) { juce::ignoreUnused(index); }

const juce::String SingToCCAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void SingToCCAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void SingToCCAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ignoreUnused(destData);
}

void SingToCCAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    juce::ignoreUnused(data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SingToCCAudioProcessor();
}
