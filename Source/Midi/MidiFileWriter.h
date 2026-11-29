#pragma once

#include <vector>

#include <juce_core/juce_core.h>

#include "CurveToCC.h"

// Writes a format-0 MIDI file: a single tempo meta event carrying the
// project's BPM (default 120) at PPQ 960, so tick position ==
// timeSeconds * (960 * bpm / 60) — timeline-absolute per the spec's tempo
// call: the curve lands at the same timeline seconds in any
// constant-tempo project, not just on a fixed 120 BPM grid.
// One CC event per CCEvent, channel 0, no notes, no other meta.
// Returns false on file-open/write failure.
bool writeCurveToMidiFile (const std::vector<CCEvent>& events,
                           const juce::File& outFile,
                           double bpm = 120.0);
