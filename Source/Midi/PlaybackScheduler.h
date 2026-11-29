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
