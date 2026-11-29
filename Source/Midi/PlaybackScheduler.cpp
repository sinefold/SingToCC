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

std::vector<CCEvent> mergeRegionEvents (const std::vector<std::pair<double, std::vector<CCEvent>>>& regionEvents)
{
    std::size_t totalCount = 0;

    for (const auto& [start, events] : regionEvents)
        totalCount += events.size();

    std::vector<CCEvent> merged;
    merged.reserve (totalCount);

    for (const auto& [startSeconds, events] : regionEvents)
    {
        for (const auto& event : events)
        {
            CCEvent translated = event;
            translated.timeSeconds += startSeconds;
            merged.push_back (translated);
        }
    }

    std::stable_sort (merged.begin(), merged.end(),
                      [] (const CCEvent& a, const CCEvent& b) { return a.timeSeconds < b.timeSeconds; });

    return merged;
}

std::vector<CCEvent> rebaseEvents (const std::vector<CCEvent>& events,
                                   double offsetSeconds)
{
    std::vector<CCEvent> rebased;
    rebased.reserve (events.size());

    for (const auto& event : events)
    {
        CCEvent translated = event;
        translated.timeSeconds -= offsetSeconds;
        rebased.push_back (translated);
    }

    return rebased;
}
