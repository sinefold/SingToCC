#include "EnvelopeFollower.h"

#include <algorithm>
#include <cmath>

namespace
{

constexpr std::size_t windowSize = 512;
constexpr std::size_t hopSize = 256;

} // namespace

std::vector<EnvelopePoint> computeEnvelope (const float* samples,
                                            std::size_t numSamples,
                                            double sampleRate)
{
    std::vector<EnvelopePoint> envelope;

    if (samples == nullptr || numSamples == 0)
        return envelope;

    // Window starts step by the hop; the last window is clipped at the end of
    // the input. An input no longer than one window yields a single point.
    const std::size_t numWindows = (numSamples <= windowSize)
                                       ? 1
                                       : 1 + (numSamples - windowSize + hopSize - 1) / hopSize;

    envelope.reserve (numWindows);

    for (std::size_t window = 0; window < numWindows; ++window)
    {
        const std::size_t start = window * hopSize;
        const std::size_t end = std::min (start + windowSize, numSamples);
        const std::size_t length = end - start;

        double sumOfSquares = 0.0;

        for (std::size_t i = start; i < end; ++i)
        {
            const double sample = static_cast<double> (samples[i]);
            sumOfSquares += sample * sample;
        }

        EnvelopePoint point;
        point.energy = static_cast<float> (std::sqrt (sumOfSquares / static_cast<double> (length)));
        point.timeSeconds = (static_cast<double> (start) + 0.5 * static_cast<double> (length)) / sampleRate;

        envelope.push_back (point);
    }

    return envelope;
}
