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
    prepareToPlayForARA(sampleRate, samplesPerBlock, getMainBusNumOutputChannels(), getProcessingPrecision());
}

void SingToCCAudioProcessor::releaseResources()
{
    releaseResourcesForARA();
}

void SingToCCAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiBuffer)
{
    juce::ScopedNoDenormals noDenormals;

    // With no ARA renderers implemented, processBlockForARA traverses the
    // instance roles without touching the buffer; the bypassed fallback
    // passes audio through unchanged (analysis-only, spec constraint).
    // MIDI-out emission of the baked curve arrives in Task 8.
    if (!processBlockForARA(buffer, isRealtime(), getPlayHead()))
        processBlockBypassed(buffer, midiBuffer);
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

double SingToCCAudioProcessor::getTailLengthSeconds() const
{
    double tail = 0.0;
    if (getTailLengthSecondsForARA(tail))
        return tail;

    return 0.0;
}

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
