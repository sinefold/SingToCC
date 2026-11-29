#include "CurvePreview.h"

#include <algorithm>

CurvePreview::CurvePreview() = default;

void CurvePreview::setCurve (const std::vector<EnvelopePoint>& curveIn)
{
    curve = curveIn;
    repaint();
}

void CurvePreview::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.fillAll (juce::Colour (0xff23232a));

    const auto yForCc = [bounds] (float cc)
    {
        return juce::jmap (cc, 0.0f, 127.0f, bounds.getBottom() - 4.0f, bounds.getY() + 4.0f);
    };

    // Grid lines across the 1..127 CC range.
    g.setColour (juce::Colour (0xff4a4a55));

    for (int cc = 0; cc <= 127; cc += 16)
        g.drawHorizontalLine (juce::roundToInt (yForCc ((float) cc)),
                              bounds.getX() + 2.0f,
                              bounds.getRight() - 2.0f);

    if (curve.empty())
    {
        g.setColour (juce::Colour (0xff8f8f9a));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("No curve yet - press Bake",
                    getLocalBounds(),
                    juce::Justification::centred);
        return;
    }

    const auto startTime = curve.front().timeSeconds;
    const auto endTime = curve.back().timeSeconds;
    const auto timeSpan = std::max (endTime - startTime, 1e-9);

    juce::Path path;

    for (std::size_t i = 0; i < curve.size(); ++i)
    {
        const auto x = bounds.getX() + 4.0f
                       + static_cast<float> ((curve[i].timeSeconds - startTime) / timeSpan)
                             * (bounds.getWidth() - 8.0f);
        const auto y = yForCc (curve[i].energy);

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    g.setColour (juce::Colour (0xff78d38b));
    g.strokePath (path, juce::PathStrokeType (2.0f));
}
