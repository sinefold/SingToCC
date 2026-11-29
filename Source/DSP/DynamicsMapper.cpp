#include "DynamicsMapper.h"

#include <algorithm>
#include <cmath>

namespace
{

float medianOfLowestDecile (std::vector<float> sortedEnergies)
{
    std::sort (sortedEnergies.begin(), sortedEnergies.end());

    // Lowest decile, at least one point.
    const auto decileCount = std::max<std::size_t> (1, (sortedEnergies.size() + 9) / 10);

    if (decileCount % 2 == 0)
        return 0.5f * (sortedEnergies[decileCount / 2 - 1] + sortedEnergies[decileCount / 2]);

    return sortedEnergies[decileCount / 2];
}

float clampTo (float value, float low, float high)
{
    return std::min (high, std::max (low, value));
}

} // namespace

float autoGateThreshold (const std::vector<EnvelopePoint>& envelope)
{
    if (envelope.empty())
        return 0.0f;

    std::vector<float> energies;
    energies.reserve (envelope.size());

    for (const auto& point : envelope)
        energies.push_back (point.energy);

    const auto maxEnergy = *std::max_element (energies.begin(), energies.end());
    const auto noiseFloor = medianOfLowestDecile (energies);

    // 2.0 safety margin over the noise floor, capped so a take with no
    // silence still leaves headroom below the quietest singing.
    return std::min (noiseFloor * 2.0f, maxEnergy * 0.5f);
}

std::vector<EnvelopePoint> applyDynamics (const std::vector<EnvelopePoint>& envelope,
                                         const DynamicsControls& controls)
{
    if (envelope.empty())
        return {};

    // Normalize the scale controls: clamp to [0, 127], swap if inverted.
    auto scaleLow = clampTo (controls.scaleLow, 0.0f, 127.0f);
    auto scaleHigh = clampTo (controls.scaleHigh, 0.0f, 127.0f);

    if (scaleLow >= scaleHigh)
        std::swap (scaleLow, scaleHigh);

    // -1 (or any negative) means "auto".
    const auto gate = (controls.gateThreshold < 0.0f) ? autoGateThreshold (envelope)
                                                      : controls.gateThreshold;

    auto maxEnergy = envelope.front().energy;

    for (const auto& point : envelope)
        maxEnergy = std::max (maxEnergy, point.energy);

    std::vector<EnvelopePoint> curve;
    curve.reserve (envelope.size());

    // All-silent take (max <= gate): flat curve at the scaleLow-mapped floor,
    // never a division by zero (Review Focus 2).
    if (maxEnergy <= gate)
    {
        for (const auto& point : envelope)
            curve.push_back ({ point.timeSeconds, scaleLow });

        return curve;
    }

    for (const auto& point : envelope)
    {
        // Clamp to [gate, max] before mapping.
        const auto energy = clampTo (point.energy, gate, maxEnergy);

        // Normalized CC units: floor 1 (at/below gate), ceiling 127 (at max).
        const auto normalized = 1.0f + 126.0f * (energy - gate) / (maxEnergy - gate);

        // Remap through the (normalized) scale range.
        const auto scaled = scaleLow + (normalized - 1.0f) / 126.0f * (scaleHigh - scaleLow);

        curve.push_back ({ point.timeSeconds, scaled });
    }

    return curve;
}
