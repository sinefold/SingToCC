#pragma once

#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "ARA/DocumentController.h"

class SingToCCAudioProcessor : public juce::AudioProcessor,
                               public juce::AudioProcessorARAExtension
{
public:
    SingToCCAudioProcessor();
    ~SingToCCAudioProcessor() override;

    //===------------------------------------------------------------------===//
    // AudioProcessor overrides
    //===------------------------------------------------------------------===//

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    // Analysis-only plugin (spec constraint): audio passes through untouched;
    // the ARA instance roles have no renderers, so processBlockForARA leaves
    // the buffer alone either way.
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiBuffer) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

private:
    // Spike (Task 2, throwaway): one-shot region info log + sample read via
    // the document controller, replaced by the real pipeline in Task 7.
    void spikeLogRegionInfo();

    std::atomic<bool> spikeLogged { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SingToCCAudioProcessor)
};
