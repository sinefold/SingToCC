#include "MusicalTime.h"

#include <algorithm>
#include <cmath>

namespace MusicalTime
{

double secondsPerBar (double bpm)
{
    // 4/4: four quarter notes per bar. The tempo comes from the document's
    // project BPM (playhead-captured, positive by contract).
    return (bpm > 0.0) ? 240.0 / bpm : 0.0;
}

double barStartSeconds (int barNumber, double bpm)
{
    // Bar numbers are 1-based: bar 1 starts at the project origin.
    if (barNumber < 1)
        return 0.0;

    return static_cast<double> (barNumber - 1) * secondsPerBar (bpm);
}

int barAtOrBefore (double seconds, double bpm)
{
    const auto spb = secondsPerBar (bpm);

    if (spb <= 0.0 || seconds < 0.0)
        return 1;

    // A position exactly on a bar line belongs to the bar starting there
    // (so the ruler labels a clicked bar line with the bar it begins).
    return static_cast<int> (std::floor (seconds / spb)) + 1;
}

double snapToBarStart (double seconds, double bpm)
{
    return barStartSeconds (barAtOrBefore (seconds, bpm), bpm);
}

std::pair<double, double> clampSelectionIntoSpan (double start, double end,
                                                  double spanStart, double spanEnd)
{
    // Clamp each bound into the span, then order them: a restored selection
    // that falls entirely outside collapses to the nearest edge.
    auto clampedStart = std::clamp (start, spanStart, spanEnd);
    auto clampedEnd = std::clamp (end, spanStart, spanEnd);

    if (clampedEnd < clampedStart)
        std::swap (clampedStart, clampedEnd);

    return { clampedStart, clampedEnd };
}

} // namespace MusicalTime
