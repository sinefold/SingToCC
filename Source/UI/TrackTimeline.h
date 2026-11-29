#pragma once

#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "../DSP/EnvelopeFollower.h"

// One audio item's span on the playback timeline with its baked curve.
// start/end are timeline-absolute seconds (ARA playback time); curve points
// are region-relative and drawn at start + t. An empty curve means the
// region exists but has no bake yet.
struct TimelineRegion
{
    double startSeconds = 0.0;
    double endSeconds = 0.0;
    std::vector<EnvelopePoint> curve;
};

// The whole-track view: every audio item on the track as a block with its
// baked CC curve inside, a bar-numbered ruler computed from the project
// tempo (4/4, MusicalTime), and two bar-snapped selection handles on the
// ruler line. The drag export carries only the curve between the handles
// (timeline-absolute timestamps, so the drop still aligns as before).
class TrackTimeline : public juce::Component
{
public:
    TrackTimeline();

    // Replaces the whole view (call after Bake / when the document
    // changed). A restoredSelection (from the ARA document) revives a
    // selection made in a previous editor window — REAPER recreates
    // editor windows at will, so the selection lives in the document.
    // Without it, an untouched selection tracks the full span and a
    // user-made one is clamped into the new span.
    void setTimelineData (std::vector<TimelineRegion> regionsIn,
                          double bpmIn,
                          std::optional<std::pair<double, double>> restoredSelection = {});

    // Fires on every selection change (bar-snapped, timeline-absolute
    // seconds) so the owning editor can store it in the document.
    std::function<void (double, double)> onSelectionChanged;

    // The current selection in timeline-absolute seconds, [start, end).
    // Defaults to the full span of all regions.
    std::pair<double, double> getSelection() const noexcept;

    void paint (juce::Graphics& g) override;

    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;

private:
    enum class DragTarget
    {
        none,
        selectionStart,
        selectionEnd
    };

    double xForSeconds (double seconds) const noexcept;
    double secondsForX (float x) const noexcept;
    double clampToView (double seconds) const noexcept;

    void refreshViewRange();
    void updateSelectionFromDrag (DragTarget target, float x);
    DragTarget hitTest (float x) const;
    juce::String selectionText() const;

    juce::Rectangle<float> rulerRect() const noexcept;
    juce::Rectangle<float> laneRect() const noexcept;

    std::vector<TimelineRegion> regions;
    double bpm = 120.0;
    double viewStart = 0.0;
    double viewEnd = 0.0;
    bool hasRegions = false;

    double selectionStart = 0.0;
    double selectionEnd = 0.0;
    bool userHasSelected = false;

    DragTarget dragTarget = DragTarget::none;
};
