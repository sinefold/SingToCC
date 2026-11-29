#include "PluginEditor.h"

#include "Midi/MidiFileWriter.h"
#include "Midi/MusicalTime.h"
#include "Midi/PlaybackScheduler.h"
#include "Debug/SingToCCLog.h"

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

    // The selection must survive REAPER recreating this editor window: every
    // change goes straight into the ARA document (state's established home).
    trackTimeline.onSelectionChanged = [this] (double startSeconds, double endSeconds)
    {
        if (auto* document = documentController())
            document->setTimelineSelection (startSeconds, endSeconds);
    };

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
    addAndMakeVisible (trackTimeline);
    addAndMakeVisible (dragHotspot);

    setSize (640, 460);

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
    gateInfoLabel.setText ("", juce::NotificationType::dontSendNotification);

    auto* document = documentController();

    if (document == nullptr)
    {
        trackTimeline.setTimelineData ({}, 120.0);
        return;
    }

    // Every audio item on the track becomes a block in the timeline view
    // (the v1 preview drew only the first region, which hid the rest).
    // Regions without a bake still show up, dimmed with a "not baked" hint.
    std::vector<TimelineRegion> spans;

    {
        const juce::ScopedReadLock documentGuard (document->getDocumentReadLock());

        for (auto* region : document->getPlaybackRegions())
        {
            TimelineRegion span;
            span.startSeconds = region->getStartInPlaybackTime();
            span.endSeconds = region->getEndInPlaybackTime();

            if (const auto analysis = document->getRegionAnalysis (region))
                span.curve = analysis->mappedCurve;

            spans.push_back (std::move (span));
        }
    }

    // The document-held selection (if the user made one in any editor
    // window) revives here, clamped into the current span.
    std::optional<std::pair<double, double>> restoredSelection;

    if (document->hasTimelineSelection())
        restoredSelection = { document->getTimelineSelectionStart(),
                               document->getTimelineSelectionEnd() };

    singToCCLog ("refresh: regions=" + juce::String ((int) spans.size())
                 + " bpm=" + juce::String (document->getProjectBpm(), 2)
                 + " restoredSelection=" + (restoredSelection.has_value() ? "yes" : "no"));

    trackTimeline.setTimelineData (std::move (spans), document->getProjectBpm(), restoredSelection);

    // The gate readout stays per-take: the first region's is shown, as v1.
    if (auto* region = document->getFirstPlaybackRegion())
    {
        if (const auto analysis = document->getRegionAnalysis (region))
        {
            gateInfoLabel.setText ("gate: " + juce::String (analysis->currentGate, 3),
                                   juce::NotificationType::dontSendNotification);
        }
    }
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

    // Only the bars between the timeline's selection handles are exported
    // (untouched handles default to the full span). The file is then
    // anchored at the selection's first bar line: tick 0 = that bar, so the
    // dropped item spans just the exported bars instead of stretching from
    // the drop point out to the last event's timeline position. Where it
    // lands is decided by the drop, as with other plugins' exports.
    const auto selection = trackTimeline.getSelection();
    const auto selectedEvents = eventsInWindow (merged, selection.first, selection.second);
    const auto anchorSeconds =
        MusicalTime::snapToBarStart (selection.first, document->getProjectBpm());
    const auto exportEvents = rebaseEvents (selectedEvents, anchorSeconds);

    singToCCLog ("export: regionsWithAnalysis=" + juce::String ((int) regionEvents.size())
                 + " mergedEvents=" + juce::String ((int) merged.size())
                 + " sel=[" + juce::String (selection.first, 3) + "," + juce::String (selection.second, 3) + "]"
                 + " anchor=" + juce::String (anchorSeconds, 3)
                 + " exported=" + juce::String ((int) exportEvents.size()));

    const auto exportFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("SingToCC-export.mid");

    // Anchor the .mid to the project's own tempo so the curve stays
    // musically aligned at any BPM (spec's tempo call).
    if (! writeCurveToMidiFile (exportEvents, exportFile, document->getProjectBpm()))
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

    // The whole-track timeline gets the bulk of the window: it has to hold
    // every audio item plus the bar ruler.
    trackTimeline.setBounds (bounds.removeFromTop (230));

    row (6);

    dragHotspot.setBounds (bounds.removeFromTop (28));
}
