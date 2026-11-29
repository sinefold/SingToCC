#pragma once

#include <vector>

#include <juce_core/juce_core.h>

#include "CurveToCC.h"

// Writes a format-0 MIDI file: single 120 BPM tempo meta event, PPQ 960,
// so tick position == timeSeconds * 1920 exactly (timeline-absolute per
// spec call). One CC event per CCEvent, channel 0, no notes, no other meta.
// Returns false on file-open/write failure.
bool writeCurveToMidiFile (const std::vector<CCEvent>& events,
                           const juce::File& outFile);
