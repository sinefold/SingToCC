#pragma once

#include <cstdint>
#include <vector>

#include "../DSP/EnvelopeFollower.h"

// One rendered CC event: value at a timeline-absolute instant.
struct CCEvent
{
    double timeSeconds;
    int ccNumber;
    uint8_t value;
};

// Samples the curve at a fixed interval (default 0.025 s = 40 Hz), CC value =
// round(curve energy at that time, linear interpolation between points),
// clamped 1..127. First event at the curve's first point time, last at or
// before the curve's last point time. Single-point curve -> single event.
// Empty curve -> empty vector.
// Pure C++ — no JUCE types.
std::vector<CCEvent> renderCCEvents (const std::vector<EnvelopePoint>& curve,
                                     int ccNumber,
                                     double intervalSeconds = 0.025);
