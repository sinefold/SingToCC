#include <cstdint>
#include <vector>

#include <juce_core/juce_core.h>

#include "Midi/CurveToCC.h"

namespace
{

std::vector<EnvelopePoint> makeCurve (std::vector<std::pair<double, float>> points)
{
    std::vector<EnvelopePoint> curve;
    curve.reserve (points.size());

    for (const auto& [time, energy] : points)
        curve.push_back ({ time, energy });

    return curve;
}

} // namespace

class CurveToCCTest : public juce::UnitTest
{
public:
    CurveToCCTest() : juce::UnitTest ("CurveToCCTest") {}

    void runTest() override
    {
        beginTest ("a 2-second flat curve at 40 Hz yields exactly 80 events, all at the curve's value and CC number");

        {
            const auto curve = makeCurve ({ { 0.0, 100.0f }, { 2.0, 100.0f } });

            const auto events = renderCCEvents (curve, 11);

            expectEquals ((int) events.size(), 80, "2.0 s / 0.025 s should give 80 events");

            expectWithinAbsoluteError (events.front().timeSeconds, 0.0, 1e-12,
                                       "first event sits at the curve's first point");

            for (const auto& event : events)
            {
                expect (event.ccNumber == 11, "every event carries the requested CC number");
                expect (event.value == (uint8_t) 100, "flat curve gives the flat value everywhere");
            }
        }

        beginTest ("a linearly rising curve gives non-decreasing, round-half-up values");

        {
            // Energies 1.0 .. 3.0 over 1 s, sampled every 0.25 s (4 events at
            // 0.0/0.25/0.5/0.75): 1.0 -> 1, 1.5 -> 2 (half rounds up),
            // 2.0 -> 2, 2.5 -> 3 (half rounds up).
            const auto curve = makeCurve ({ { 0.0, 1.0f }, { 1.0, 3.0f } });

            const auto events = renderCCEvents (curve, 11, 0.25);

            expectEquals ((int) events.size(), 4);

            const std::vector<uint8_t> expected { 1, 2, 2, 3 };

            for (std::size_t i = 0; i < expected.size(); ++i)
                expect (events[i].value == expected[i],
                        "event " + juce::String (static_cast<int> (i)) + " should be "
                            + juce::String (expected[i]) + ", got "
                            + juce::String ((int) events[i].value));

            for (std::size_t i = 1; i < events.size(); ++i)
                expect (events[i].value >= events[i - 1].value, "values must not decrease on a rising curve");
        }

        beginTest ("a single-point curve yields a single event at that point");

        {
            const auto curve = makeCurve ({ { 0.3, 100.0f } });

            const auto events = renderCCEvents (curve, 74);

            expectEquals ((int) events.size(), 1);
            expectWithinAbsoluteError (events[0].timeSeconds, 0.3, 1e-12);
            expect (events[0].value == (uint8_t) 100);
            expect (events[0].ccNumber == 74);
        }

        beginTest ("an empty curve yields no events");

        {
            const std::vector<EnvelopePoint> emptyCurve;

            expect (renderCCEvents (emptyCurve, 11).empty());
        }

        beginTest ("an interval larger than the curve span yields exactly one event");

        {
            const auto curve = makeCurve ({ { 0.0, 64.0f }, { 0.5, 64.0f } });

            const auto events = renderCCEvents (curve, 11, 1.0);

            expectEquals ((int) events.size(), 1);
            expectWithinAbsoluteError (events[0].timeSeconds, 0.0, 1e-12);
            expect (events[0].value == (uint8_t) 64);
        }

        beginTest ("values are clamped to the 1..127 CC range");

        {
            const auto curve = makeCurve ({ { 0.0, 0.0f }, { 1.0, 200.0f } });

            const auto events = renderCCEvents (curve, 1, 0.25);

            expectEquals ((int) events.size(), 4);
            expect (events.front().value == (uint8_t) 1, "below-floor curve energy clamps up to 1");
            expect (events.back().value == (uint8_t) 127, "above-ceiling curve energy clamps down to 127");
        }
    }
};

static CurveToCCTest curveToCCTest;
