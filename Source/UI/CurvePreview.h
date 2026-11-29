#pragma once

#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "../DSP/EnvelopeFollower.h"

// Paints an EnvelopePoint curve (CC units, 0..127) as a polyline with grid
// lines across the 1..127 CC range.
class CurvePreview : public juce::Component
{
public:
    CurvePreview();

    void setCurve (const std::vector<EnvelopePoint>& curveIn);

    void paint (juce::Graphics& g) override;

private:
    std::vector<EnvelopePoint> curve;
};
