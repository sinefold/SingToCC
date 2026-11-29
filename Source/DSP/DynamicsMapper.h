#pragma once

#include <vector>

#include "EnvelopeFollower.h"

// Control state for the dynamics mapping stage. Not host-automatable
// parameters — this state lives in the ARA document (spec constraint).
struct DynamicsControls
{
    float gateThreshold;  // raw envelope energy; <= means silence. -1.0f means "auto"
    float scaleLow;       // output CC floor, 0..127
    float scaleHigh;      // output CC ceiling, 0..127, must be > scaleLow
};

// Noise-floor estimate for the auto gate: the median of the lowest decile
// of envelope energies, times 2.0 safety margin, clamped to the overall max
// energy * 0.5 (headroom in takes with no silence) AND to the overall min
// energy * 0.9 (a no-silence take's quietest energies are singing — the gate
// must sit below them, Review Focus 1).
float autoGateThreshold (const std::vector<EnvelopePoint>& envelope);

// Returns a curve with energy remapped to CC units:
//   e <= gate            -> 1 (floor; silence = air-runs-out, spec decision)
//   gate < e <= max      -> 1 + 126 * (e - gate) / (max - gate)
// then remapped through [scaleLow, scaleHigh]: out = scaleLow +
//   (norm - 1) / 126 * (scaleHigh - scaleLow).
// Envelope energies are clamped to [gate, max] before mapping.
// scaleLow/scaleHigh are normalized on input: scaleLow >= scaleHigh are
// swapped; each clamped to [0, 127].
// Empty envelope -> empty result. All-silent envelope (max <= gate) ->
// flat curve at the scaleLow-mapped floor, never division by zero.
// Per-piece scope (spec decision): max is the maximum energy of THIS
// envelope. Pure C++ — no JUCE types.
std::vector<EnvelopePoint> applyDynamics (const std::vector<EnvelopePoint>& envelope,
                                          const DynamicsControls& controls);
