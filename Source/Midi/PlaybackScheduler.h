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
