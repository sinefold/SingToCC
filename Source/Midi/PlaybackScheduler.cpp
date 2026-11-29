#include "PlaybackScheduler.h"

#include <algorithm>

std::vector<CCEvent> eventsInWindow (const std::vector<CCEvent>& events,
                                     double windowStartSeconds,
                                     double windowEndSeconds)
{
    if (events.empty() || windowEndSeconds <= windowStartSeconds)
        return {};

    // Binary search for the due range: first event at/after the window start,
    // first event at/after the window end (exclusive).
    const auto firstDue = std::lower_bound (events.begin(), events.end(), windowStartSeconds,
                                            [] (const CCEvent& event, double windowStart)
                                            { return event.timeSeconds < windowStart; });

    const auto endDue = std::lower_bound (events.begin(), events.end(), windowEndSeconds,
                                          [] (const CCEvent& event, double windowEnd)
                                          { return event.timeSeconds < windowEnd; });

    return { firstDue, endDue };
}
