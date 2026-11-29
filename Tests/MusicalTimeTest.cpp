#include <juce_core/juce_core.h>

#include "Midi/MusicalTime.h"

class MusicalTimeTest : public juce::UnitTest
{
public:
    MusicalTimeTest() : juce::UnitTest ("MusicalTimeTest") {}

    void runTest() override
    {
        beginTest ("a 4/4 bar at 120 BPM spans two seconds");

        expectWithinAbsoluteError (MusicalTime::secondsPerBar (120.0), 2.0, 1e-12);

        beginTest ("at 90 BPM a bar spans 8/3 seconds");

        expectWithinAbsoluteError (MusicalTime::secondsPerBar (90.0), 8.0 / 3.0, 1e-12);

        beginTest ("bar 1 starts at the project origin; bar n at (n-1) bars");

        expectWithinAbsoluteError (MusicalTime::barStartSeconds (1, 120.0), 0.0, 1e-12);
        expectWithinAbsoluteError (MusicalTime::barStartSeconds (3, 120.0), 4.0, 1e-12);

        beginTest ("a position exactly on a bar line belongs to the bar starting there");

        expectEquals (MusicalTime::barAtOrBefore (0.0, 120.0), 1);
        expectEquals (MusicalTime::barAtOrBefore (1.999, 120.0), 1);
        expectEquals (MusicalTime::barAtOrBefore (2.0, 120.0), 2);
        expectEquals (MusicalTime::barAtOrBefore (7.9, 120.0), 4);

        beginTest ("snapping rounds down to the containing bar's start");

        expectWithinAbsoluteError (MusicalTime::snapToBarStart (3.9, 120.0), 2.0, 1e-12);
        expectWithinAbsoluteError (MusicalTime::snapToBarStart (2.0, 120.0), 2.0, 1e-12,
                                   "already on a bar line: unchanged");
        expectWithinAbsoluteError (MusicalTime::snapToBarStart (0.5, 120.0), 0.0, 1e-12,
                                   "inside bar 1: clamps to the origin");

        beginTest ("positions before the project origin clamp to bar 1's start");

        expectWithinAbsoluteError (MusicalTime::snapToBarStart (-5.0, 120.0), 0.0, 1e-12);
        expectEquals (MusicalTime::barAtOrBefore (-5.0, 120.0), 1);

        beginTest ("an in-range selection passes through clampSelectionIntoSpan untouched");

        {
            const auto clamped = MusicalTime::clampSelectionIntoSpan (10.0, 20.0, 5.0, 30.0);

            expectWithinAbsoluteError (clamped.first, 10.0, 1e-12);
            expectWithinAbsoluteError (clamped.second, 20.0, 1e-12);
        }

        beginTest ("an out-of-range selection clamps to the span edges");

        {
            const auto clamped = MusicalTime::clampSelectionIntoSpan (1.0, 40.0, 5.0, 30.0);

            expectWithinAbsoluteError (clamped.first, 5.0, 1e-12, "start clamps up to the span start");
            expectWithinAbsoluteError (clamped.second, 30.0, 1e-12, "end clamps down to the span end");
        }

        beginTest ("an inverted selection is swapped, then clamped");

        {
            const auto clamped = MusicalTime::clampSelectionIntoSpan (20.0, 10.0, 5.0, 30.0);

            expectWithinAbsoluteError (clamped.first, 10.0, 1e-12);
            expectWithinAbsoluteError (clamped.second, 20.0, 1e-12);
        }

        beginTest ("a selection entirely outside the span collapses to the nearest edge");

        {
            const auto clamped = MusicalTime::clampSelectionIntoSpan (10.0, 20.0, 30.0, 40.0);

            expectWithinAbsoluteError (clamped.first, 30.0, 1e-12);
            expectWithinAbsoluteError (clamped.second, 30.0, 1e-12);
        }
    }
};

static MusicalTimeTest musicalTimeTest;
