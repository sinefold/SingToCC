#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "UI/TrackTimeline.h"

class SingToCCAudioProcessorEditor;

// The drag hotspot: a label that starts an external file drag carrying the
// rendered .mid (CC-only, spec decision).
class DragExportLabel : public juce::Label
{
public:
    explicit DragExportLabel (SingToCCAudioProcessorEditor& editorIn);

    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;

private:
    SingToCCAudioProcessorEditor& editor;
    bool dragStarted = false;
};

class SingToCCAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::ComboBox::Listener,
                                      private juce::Slider::Listener,
                                      private juce::Button::Listener
{
public:
    explicit SingToCCAudioProcessorEditor (SingToCCAudioProcessor& processor);
    ~SingToCCAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    // The document controller of this plugin instance's ARA document, or null
    // when the instance is not ARA-bound. Never cached across events.
    SingToCCDocumentController* documentController() const;

private:
    // Drag hotspot behaviour (the "Drag me" label calls into these).
    friend class DragExportLabel;

    void beginDragExport();

    // Pulls the current control state into the widgets and the current baked
    // curve into the preview.
    void refreshFromDocument();

    void comboBoxChanged (juce::ComboBox* comboBox) override;
    void sliderValueChanged (juce::Slider* slider) override;
    void buttonClicked (juce::Button* button) override;

    void syncControlsFromDocument();

    SingToCCAudioProcessor& processorRef;

    juce::Label ccLabel;
    juce::ComboBox ccBox;

    juce::Label gateLabel;
    juce::Slider gateSlider;
    juce::ToggleButton autoGateButton;

    juce::Label scaleLowLabel;
    juce::Slider scaleLowSlider;

    juce::Label scaleHighLabel;
    juce::Slider scaleHighSlider;

    juce::TextButton bakeButton;
    juce::Label gateInfoLabel;

    TrackTimeline trackTimeline;
    DragExportLabel dragHotspot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SingToCCAudioProcessorEditor)
};
