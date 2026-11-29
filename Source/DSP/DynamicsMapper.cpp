#include "DynamicsMapper.h"

#include <algorithm>
#include <cmath>

namespace
{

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

    std::sort (energies.begin(), energies.end());

    const auto minEnergy = energies.front();
    const auto maxEnergy = energies.back();

    // Noise floor: median of the lowest decile, at least one point.
    const auto decileCount = std::max<std::size_t> (1, (energies.size() + 9) / 10);

    const auto noiseFloor = (decileCount % 2 == 0)
                                 ? 0.5f * (energies[decileCount / 2 - 1] + energies[decileCount / 2])
                                 : energies[decileCount / 2];

    // 2.0 safety margin over the noise floor, capped so that
    //   - a take with no silence still leaves headroom below the loudest
    //     (max * 0.5), and
    //   - a take whose quietest energies are real singing keeps the gate
    //     below the quietest sung point (min * 0.9), so nothing in a
    //     no-silence take is read as "air ran out" (Review Focus 1).
    // For takes containing digital silence the min cap binds to ~0 and the
    // floor comes from the normalization mapping itself, as before.
    return std::min ({ noiseFloor * 2.0f, maxEnergy * 0.5f, minEnergy * 0.9f });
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
