#include "PluginEditor.h"

#include "Midi/MidiFileWriter.h"
#include "Midi/PlaybackScheduler.h"

namespace
{

juce::String ccItemName (int ccNumber)
{
    return "CC " + juce::String (ccNumber);
}

} // namespace

// The drag hotspot: a label that starts an external file drag carrying the
// rendered .mid (CC-only, spec decision).
DragExportLabel::DragExportLabel (SingToCCAudioProcessorEditor& editorIn)
    : editor (editorIn)
{
}

void DragExportLabel::mouseDrag (const juce::MouseEvent& event)
{
    juce::Label::mouseDrag (event);

    if (event.getDistanceFromDragStart() < 8 || dragStarted)
        return;

    editor.beginDragExport();
    dragStarted = true;
}

void DragExportLabel::mouseUp (const juce::MouseEvent& event)
{
    juce::Label::mouseUp (event);
    dragStarted = false;
}

SingToCCAudioProcessorEditor::SingToCCAudioProcessorEditor (SingToCCAudioProcessor& processor)
    : AudioProcessorEditor (&processor),
      processorRef (processor),
      dragHotspot (*this)
{
    ccLabel.setText ("Target CC", juce::NotificationType::dontSendNotification);

    for (int cc = 0; cc < 128; ++cc)
        ccBox.addItem (ccItemName (cc), cc + 1);

    ccBox.addListener (this);

    gateLabel.setText ("Gate", juce::NotificationType::dontSendNotification);

    gateSlider.setRange (0.0, 1.0, 0.001);
    gateSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gateSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    gateSlider.addListener (this);

    autoGateButton.setButtonText ("Auto");
    autoGateButton.addListener (this);

    scaleLowLabel.setText ("Scale low", juce::NotificationType::dontSendNotification);

    scaleLowSlider.setRange (0.0, 127.0, 1.0);
    scaleLowSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    scaleLowSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    scaleLowSlider.addListener (this);

    scaleHighLabel.setText ("Scale high", juce::NotificationType::dontSendNotification);

    scaleHighSlider.setRange (0.0, 127.0, 1.0);
    scaleHighSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    scaleHighSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    scaleHighSlider.addListener (this);

    bakeButton.setButtonText ("Bake");
    bakeButton.addListener (this);

    gateInfoLabel.setJustificationType (juce::Justification::centredLeft);
    gateInfoLabel.setFont (juce::Font (juce::FontOptions (13.0f)));

    dragHotspot.setText ("Drag me -> .mid", juce::NotificationType::dontSendNotification);
    dragHotspot.setJustificationType (juce::Justification::centred);
    dragHotspot.setColour (juce::Label::textColourId, juce::Colour (0xffe8c268));
    dragHotspot.setColour (juce::Label::backgroundColourId, juce::Colour (0xff3a3a44));

    addAndMakeVisible (ccLabel);
    addAndMakeVisible (ccBox);
    addAndMakeVisible (gateLabel);
    addAndMakeVisible (gateSlider);
    addAndMakeVisible (autoGateButton);
    addAndMakeVisible (scaleLowLabel);
    addAndMakeVisible (scaleLowSlider);
    addAndMakeVisible (scaleHighLabel);
    addAndMakeVisible (scaleHighSlider);
    addAndMakeVisible (bakeButton);
    addAndMakeVisible (gateInfoLabel);
    addAndMakeVisible (curvePreview);
    addAndMakeVisible (dragHotspot);

    setSize (360, 420);

    syncControlsFromDocument();
    refreshFromDocument();
}

SingToCCAudioProcessorEditor::~SingToCCAudioProcessorEditor()
{
    ccBox.removeListener (this);
    gateSlider.removeListener (this);
    scaleLowSlider.removeListener (this);
    scaleHighSlider.removeListener (this);
    bakeButton.removeListener (this);
    autoGateButton.removeListener (this);
}

SingToCCDocumentController* SingToCCAudioProcessorEditor::documentController() const
{
    return processorRef.getSingToCCDocumentController();
}

void SingToCCAudioProcessorEditor::syncControlsFromDocument()
{
    if (auto* document = documentController())
    {
        const auto cc = document->getTargetCcNumber();

        if (cc >= 0 && cc < 128)
            ccBox.setSelectedId (cc + 1, juce::NotificationType::dontSendNotification);

        const auto gate = document->getManualGate();
        const auto isAuto = gate < 0.0f;

        autoGateButton.setToggleState (isAuto, juce::NotificationType::dontSendNotification);
        gateSlider.setEnabled (! isAuto);
        gateSlider.setValue (isAuto ? 0.0 : gate, juce::NotificationType::dontSendNotification);

        scaleLowSlider.setValue (document->getScaleLow(), juce::NotificationType::dontSendNotification);
        scaleHighSlider.setValue (document->getScaleHigh(), juce::NotificationType::dontSendNotification);
    }
    else
    {
        // Not ARA-bound: nothing to bake from — say so.
        ccBox.setEnabled (false);
        gateSlider.setEnabled (false);
        autoGateButton.setEnabled (false);
        scaleLowSlider.setEnabled (false);
        scaleHighSlider.setEnabled (false);
        bakeButton.setEnabled (false);
    }
}

void SingToCCAudioProcessorEditor::refreshFromDocument()
{
    curvePreview.setCurve ({});
    gateInfoLabel.setText ("", juce::NotificationType::dontSendNotification);

    auto* document = documentController();

    if (document == nullptr)
        return;

    auto* region = document->getFirstPlaybackRegion();

    if (region == nullptr)
        return;

    const auto analysis = document->getRegionAnalysis (region);

    if (analysis == nullptr)
        return;

    curvePreview.setCurve (analysis->mappedCurve);
    gateInfoLabel.setText ("gate: " + juce::String (analysis->currentGate, 3),
                           juce::NotificationType::dontSendNotification);
}

void SingToCCAudioProcessorEditor::beginDragExport()
{
    auto* document = documentController();

    if (document == nullptr)
        return;

    // Collect EVERY region's baked curve, timeline-absolute: a split item's
    // pieces each carry their own curve (per-piece normalization, spec
    // decision), and the drop must deliver all of them — not just piece one.
    std::vector<std::pair<double, std::vector<CCEvent>>> regionEvents;

    {
        const juce::ScopedReadLock documentGuard (document->getDocumentReadLock());

        for (auto* region : document->getPlaybackRegions())
        {
            const auto analysis = document->getRegionAnalysis (region);

            if (analysis == nullptr)
                continue;

            regionEvents.emplace_back (region->getStartInPlaybackTime(), analysis->ccEvents);
        }
    }

    if (regionEvents.empty())
        return;

    const auto merged = mergeRegionEvents (regionEvents);

    const auto exportFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("SingToCC-export.mid");

    // Anchor the .mid to the project's own tempo so the curve stays
    // timeline-absolute at any BPM (spec's tempo call).
    if (! writeCurveToMidiFile (merged, exportFile, document->getProjectBpm()))
        return;

    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ exportFile.getFullPathName() }, true, this);
}

void SingToCCAudioProcessorEditor::comboBoxChanged (juce::ComboBox* comboBox)
{
    if (comboBox != &ccBox)
        return;

    if (auto* document = documentController())
    {
        const auto selectedId = ccBox.getSelectedId();

        if (selectedId > 0)
            document->setTargetCcNumber (selectedId - 1);
    }
}

void SingToCCAudioProcessorEditor::sliderValueChanged (juce::Slider* slider)
{
    auto* document = documentController();

    if (document == nullptr)
        return;

    if (slider == &gateSlider)
    {
        if (! autoGateButton.getToggleState())
            document->setManualGate ((float) gateSlider.getValue());
    }
    else if (slider == &scaleLowSlider)
    {
        document->setScaleLow ((float) scaleLowSlider.getValue());
    }
    else if (slider == &scaleHighSlider)
    {
        document->setScaleHigh ((float) scaleHighSlider.getValue());
    }
}

void SingToCCAudioProcessorEditor::buttonClicked (juce::Button* button)
{
    auto* document = documentController();

    if (document == nullptr)
        return;

    if (button == &bakeButton)
    {
        // The explicit apply (spec decision: no live update while controls
        // are dragged — sing, look, adjust, bake).
        document->bake();
        refreshFromDocument();
    }
    else if (button == &autoGateButton)
    {
        if (autoGateButton.getToggleState())
        {
            document->setManualGate (-1.0f);
            gateSlider.setEnabled (false);
        }
        else
        {
            gateSlider.setEnabled (true);
            document->setManualGate ((float) gateSlider.getValue());
        }
    }
}

void SingToCCAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e1e22));

    if (documentController() == nullptr)
    {
        g.setColour (juce::Colour (0xffc05050));
        g.setFont (juce::FontOptions (14.0f));
        g.drawText ("Not ARA-bound - insert on an audio item's track",
                    getLocalBounds().reduced (12),
                    juce::Justification::centred);
    }
}

void SingToCCAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (10);

    auto row = [&bounds] (int height)
    {
        return bounds.removeFromTop (height);
    };

    // Target CC row
    {
        auto r = row (26);
        ccLabel.setBounds (r.removeFromLeft (90));
        ccBox.setBounds (r);
    }

    // Gate row: slider + Auto toggle
    {
        auto r = row (26);
        gateLabel.setBounds (r.removeFromLeft (90));
        autoGateButton.setBounds (r.removeFromRight (60));
        gateSlider.setBounds (r);
    }

    row (6);

    // Scale rows
    {
        auto r = row (26);
        scaleLowLabel.setBounds (r.removeFromLeft (90));
        scaleLowSlider.setBounds (r);
    }

    {
        auto r = row (26);
        scaleHighLabel.setBounds (r.removeFromLeft (90));
        scaleHighSlider.setBounds (r);
    }

    row (6);

    bakeButton.setBounds (row (30));

    gateInfoLabel.setBounds (row (18));

    row (6);

    curvePreview.setBounds (bounds.removeFromTop (140));

    row (6);

    dragHotspot.setBounds (bounds.removeFromTop (28));
}
