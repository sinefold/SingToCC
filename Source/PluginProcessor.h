#pragma once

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

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiBuffer) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    // The ARA document controller specialisation of this instance's document,
    // or null when the instance is not ARA-bound (editor use).
    SingToCCDocumentController* getSingToCCDocumentController() const;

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
    // MIDI-out emission of the baked curve (Task 8): adds the CC events due
    // in this block's playback window to midiBuffer, with sample offsets.
    void emitBakedCurve(const juce::AudioPlayHead::PositionInfo& position,
                        int numSamples,
                        juce::MidiBuffer& midiBuffer);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SingToCCAudioProcessor)
};
