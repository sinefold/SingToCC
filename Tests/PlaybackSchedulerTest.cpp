#include <vector>

#include <juce_core/juce_core.h>

#include "Midi/PlaybackScheduler.h"

namespace
{

std::vector<CCEvent> threeEvents()
{
    return { { 0.0, 11, 10 }, { 0.5, 11, 60 }, { 1.0, 11, 127 } };
}

} // namespace

class PlaybackSchedulerTest : public juce::UnitTest
{
public:
    PlaybackSchedulerTest() : juce::UnitTest ("PlaybackSchedulerTest") {}

    void runTest() override
    {
        beginTest ("a window between two events returns exactly the event it contains");

        {
            const auto due = eventsInWindow (threeEvents(), 0.25, 0.75);

            expectEquals ((int) due.size(), 1, "only the 0.5 s event is due");
            expect (due[0].timeSeconds == 0.5);
            expect (due[0].value == (uint8_t) 60);
        }

        beginTest ("window boundaries: inclusive start, exclusive end");

        {
            // Window [0.5, 1.0): includes the 0.5 s event, excludes the 1.0 s one.
            const auto due = eventsInWindow (threeEvents(), 0.5, 1.0);

            expectEquals ((int) due.size(), 1);
            expect (due[0].timeSeconds == 0.5, "an event exactly at window start is included");

            // Window [0.25, 0.5): the 0.5 s event sits exactly at the end — excluded.
            const auto dueBeforeEnd = eventsInWindow (threeEvents(), 0.25, 0.5);

            expect (dueBeforeEnd.empty(), "an event exactly at window end is excluded");
        }

        beginTest ("empty events yield nothing for any window");

        {
            expect (eventsInWindow ({}, 0.0, 1.0).empty());
        }

        beginTest ("a window past the last event yields nothing");

        {
            expect (eventsInWindow (threeEvents(), 1.5, 2.0).empty());
        }

        beginTest ("a window covering everything returns everything in order");

        {
            const auto due = eventsInWindow (threeEvents(), 0.0, 2.0);

            expectEquals ((int) due.size(), 3);
            expect (due[0].timeSeconds == 0.0);
            expect (due[1].timeSeconds == 0.5);
            expect (due[2].timeSeconds == 1.0);
        }
        beginTest ("per-region event lists merge into one time-sorted timeline-absolute stream");

        {
            // Two regions' region-relative curves, offset by their playback
            // starts; the merged stream must carry every event, translated,
            // and sorted by timeline time regardless of input order.
            const std::vector<std::pair<double, std::vector<CCEvent>>> regionEvents {
                { 1.0, { { 0.0, 11, 10 }, { 1.5, 11, 60 } } },
                { 0.0, { { 1.75, 11, 40 } } },
            };

            const auto merged = mergeRegionEvents (regionEvents);

            expectEquals ((int) merged.size(), 3, "every region's events are exported");

            expectWithinAbsoluteError (merged[0].timeSeconds, 1.0, 1e-12);
            expect (merged[0].value == (uint8_t) 10);

            expectWithinAbsoluteError (merged[1].timeSeconds, 1.75, 1e-12,
                                       "events sort by timeline position, not region order");
            expect (merged[1].value == (uint8_t) 40);

            expectWithinAbsoluteError (merged[2].timeSeconds, 2.5, 1e-12);
            expect (merged[2].value == (uint8_t) 60);
        }

        beginTest ("merging no regions yields nothing");

        {
            expect (mergeRegionEvents ({}).empty());
        }

        beginTest ("rebasing shifts every event by the anchor so the file starts at zero");

        {
            const std::vector<CCEvent> windowed { { 1.75, 11, 40 }, { 2.5, 11, 60 }, { 3.0, 11, 127 } };

            const auto rebased = rebaseEvents (windowed, 1.75);

            expectEquals ((int) rebased.size(), 3, "every event is kept");
            expectWithinAbsoluteError (rebased[0].timeSeconds, 0.0, 1e-12,
                                       "the event at the anchor becomes tick 0");
            expectWithinAbsoluteError (rebased[1].timeSeconds, 0.75, 1e-12);
            expectWithinAbsoluteError (rebased[2].timeSeconds, 1.25, 1e-12);
            expect (rebased[1].ccNumber == 11, "CC numbers are untouched");
            expect (rebased[1].value == (uint8_t) 60, "values are untouched");
        }

        beginTest ("rebasing an empty list yields nothing");

        {
            expect (rebaseEvents ({}, 3.0).empty());
        }
    }
};

static PlaybackSchedulerTest playbackSchedulerTest;
