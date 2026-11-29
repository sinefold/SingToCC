#include "CurveToCC.h"

#include <algorithm>
#include <cmath>

namespace
{

// Linear interpolation of the curve's energy at time t; outside the curve's
// time range the nearest endpoint's energy holds.
float energyAt (const std::vector<EnvelopePoint>& curve, double timeSeconds)
{
    const auto& first = curve.front();
    const auto& last = curve.back();

    if (timeSeconds <= first.timeSeconds)
        return first.energy;

    if (timeSeconds >= last.timeSeconds)
        return last.energy;

    // Find the segment [left, right] containing timeSeconds: the first point
    // strictly after t, and its predecessor.
    const auto upper = std::upper_bound (curve.begin(), curve.end(), timeSeconds,
                                         [] (double t, const EnvelopePoint& point)
                                         { return t < point.timeSeconds; });

    const auto& left = *(upper - 1);
    const auto& right = *upper;
    const auto segmentLength = right.timeSeconds - left.timeSeconds;

    if (segmentLength <= 0.0)
        return left.energy;

    const auto proportion = (timeSeconds - left.timeSeconds) / segmentLength;

    return static_cast<float> (left.energy + proportion * (right.energy - left.energy));
}

// Round-half-up, clamped to the CC range 1..127.
uint8_t ccValueFrom (float energy)
{
    const double rounded = std::floor (static_cast<double> (energy) + 0.5);
    const double clamped = std::min (127.0, std::max (1.0, rounded));

    return static_cast<uint8_t> (clamped);
}

} // namespace

std::vector<CCEvent> renderCCEvents (const std::vector<EnvelopePoint>& curve,
                                     int ccNumber,
                                     double intervalSeconds)
{
    std::vector<CCEvent> events;

    if (curve.empty())
        return events;

    const auto startTime = curve.front().timeSeconds;
    const auto endTime = curve.back().timeSeconds;
    const auto span = endTime - startTime;

    // Number of events on the grid [start, start + interval, ...] that stay
    // at or before the curve's last point; a curve no longer than one
    // interval yields a single event. The epsilon guards the exact-multiple
    // case against floating point (e.g. span 2.0 / interval 0.025).
    std::size_t numEvents = 1;

    if (span > 0.0 && intervalSeconds > 0.0)
    {
        const auto ratio = span / intervalSeconds;
        const auto gridSteps = static_cast<long long> (std::floor (ratio + 1e-6));
        numEvents = static_cast<std::size_t> (std::max<long long> (1, gridSteps));
    }

    events.reserve (numEvents);

    for (std::size_t k = 0; k < numEvents; ++k)
    {
        const auto eventTime = startTime + static_cast<double> (k) * intervalSeconds;

        CCEvent event;
        event.timeSeconds = eventTime;
        event.ccNumber = ccNumber;
        event.value = ccValueFrom (energyAt (curve, eventTime));

        events.push_back (event);
    }

    return events;
}
