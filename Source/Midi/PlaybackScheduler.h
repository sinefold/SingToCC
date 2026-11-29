#pragma once

#include <vector>

#include "CurveToCC.h"

// Given the baked CC events (timeline-absolute seconds) and a playback
// window, returns the events due in that window: inclusive start, exclusive
// end. Events must be sorted by time (renderCCEvents guarantees this).
// Pure C++ — no JUCE types.
std::vector<CCEvent> eventsInWindow (const std::vector<CCEvent>& events,
                                     double windowStartSeconds,
                                     double windowEndSeconds);

// Merges per-region CC event lists (each region-relative, paired with the
// region's playback start in timeline seconds) into one timeline-absolute,
// time-sorted stream — the drag export must carry every region's curve, not
// just the first (per-piece normalization, spec decision).
// Pure C++ — no JUCE types.
std::vector<CCEvent> mergeRegionEvents (const std::vector<std::pair<double, std::vector<CCEvent>>>& regionEvents);

// Shifts every event earlier by offsetSeconds, values and CC numbers
// untouched. The drag export anchors the .mid at the selection's first bar
// line: tick 0 = that bar, so the dropped item spans just the selected bars
// (REAPER sizes a dropped .mid's item from the events' positions in the
// file — timeline-absolute times made every drop a "bar 1 out to the last
// event" item). The caller must filter to events at/after the offset first
// (eventsInWindow does this); events before it would go negative here.
// Pure C++ — no JUCE types.
std::vector<CCEvent> rebaseEvents (const std::vector<CCEvent>& events,
                                   double offsetSeconds);
