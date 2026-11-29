#pragma once

#include <utility>

// Musical position math for the timeline view's bar ruler and the drag-out
// selection (whole-track view, bar-numbered ruler, bar-snapped handles).
//
// v1's model, unchanged by this feature: 4/4 meter at the project's current
// tempo, captured from the playhead (the same BPM the .mid export anchors
// to). Pure functions, no JUCE dependency, so the console test runner can
// exercise them without a plugin instance.

namespace MusicalTime
{

// Seconds in one 4/4 bar at the given tempo (four quarter notes).
double secondsPerBar (double bpm);

// Timeline-absolute start of a 1-based bar number: bar 1 starts at 0.
// Bar numbers below 1 clamp to bar 1's start (the project origin).
double barStartSeconds (int barNumber, double bpm);

// The 1-based bar whose start lies at or before the given timeline second.
// A position exactly on a bar line belongs to the bar starting there.
// Positions before the project origin clamp to bar 1.
int barAtOrBefore (double seconds, double bpm);

// The given position snapped down to the start of its containing bar.
double snapToBarStart (double seconds, double bpm);

// Clamps a selection range into [spanStart, spanEnd], keeping start <= end.
// Used when a saved selection (held in the ARA document, because REAPER
// recreates editor windows at will) is restored into a timeline whose
// spans may since have changed (audio re-recorded, split or trimmed).
// A selection entirely outside the span collapses to the nearest edge.
std::pair<double, double> clampSelectionIntoSpan (double start, double end,
                                                  double spanStart, double spanEnd);

} // namespace MusicalTime
