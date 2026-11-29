#pragma once

#include <cstddef>
#include <vector>

// One point of an energy envelope: the RMS energy of an analysis window,
// timestamped at the window's center.
struct EnvelopePoint
{
    double timeSeconds;
    float energy;
};

// RMS energy envelope: window 512 samples, hop 256 samples, computed over
// numSamples. energy is the RMS of each window (0.0f for a window of all
// zeros); windows past the end are shorter and RMS'd over what remains.
// numSamples == 0 (or a null buffer) yields an empty envelope.
// Pure C++ — no JUCE types (global constraint).
std::vector<EnvelopePoint> computeEnvelope (const float* samples,
                                            std::size_t numSamples,
                                            double sampleRate);
