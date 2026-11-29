#include <cmath>
#include <vector>

#include <juce_core/juce_core.h>

#include "DSP/DynamicsMapper.h"

namespace
{

std::vector<EnvelopePoint> makeEnvelope (const std::vector<float>& energies, double startSeconds = 0.0, double stepSeconds = 0.1)
{
    std::vector<EnvelopePoint> envelope;
    envelope.reserve (energies.size());

    for (std::size_t i = 0; i < energies.size(); ++i)
        envelope.push_back ({ startSeconds + static_cast<double> (i) * stepSeconds, energies[i] });

    return envelope;
}

DynamicsControls defaultControls()
{
    return { -1.0f, 1.0f, 127.0f };   // auto gate, scale 1..127
}

} // namespace

class DynamicsMapperTest : public juce::UnitTest
{
public:
    DynamicsMapperTest() : juce::UnitTest ("DynamicsMapperTest") {}

    void runTest() override
    {
        beginTest ("auto gate: median of the lowest decile times two, capped at half the take's max");

        {
            // 20 points: 10 at 0.02 (noise floor), 10 at 0.9 (singing).
            // Lowest decile = 2 points at 0.02 -> median 0.02 -> gate 0.04,
            // far below the cap of 0.45.
            std::vector<float> energies (10, 0.02f);
            energies.insert (energies.end(), 10, 0.9f);

            expectWithinAbsoluteError (autoGateThreshold (makeEnvelope (energies)), 0.04f, 1e-6f);
        }

        beginTest ("auto gate: a take with no silence still leaves headroom below the quietest singing");

        {
            // All points at 0.4: raw gate estimate would be 0.8, but the cap is
            // max * 0.5 = 0.2, so the gate sits below every sung point.
            const auto envelope = makeEnvelope (std::vector<float> (50, 0.4f));

            const auto gate = autoGateThreshold (envelope);
            expect (gate < 0.4f, "gate must sit below the quietest singing (gate="
                                     + juce::String (gate) + ")");

            const auto curve = applyDynamics (envelope, defaultControls());

            expect (curve.size() == envelope.size());

            for (const auto& point : curve)
                expect (point.energy > 1.0f && point.energy <= 127.0f,
                        "no-silence take must not be squashed to the floor (energy="
                            + juce::String (point.energy) + ")");
        }

        beginTest ("spanning envelope maps the loudest point to scaleHigh and gated points to the floor");

        {
            std::vector<float> energies (10, 0.02f);
            energies.insert (energies.end(), 10, 0.9f);

            const auto curve = applyDynamics (makeEnvelope (energies), defaultControls());

            expect (curve.size() == 20);

            for (std::size_t i = 0; i < 10; ++i)
                expectWithinAbsoluteError (curve[i].energy, 1.0f, 1e-4f,
                                           "energy at/below the gate maps to the CC floor 1");

            for (std::size_t i = 10; i < 20; ++i)
                expectWithinAbsoluteError (curve[i].energy, 127.0f, 1e-4f,
                                           "the loudest point maps to scaleHigh 127");
        }

        beginTest ("all-silence envelope yields a flat floor curve, never NaN or division by zero");

        {
            const auto silence = makeEnvelope (std::vector<float> (40, 0.0f));

            const auto curve = applyDynamics (silence, defaultControls());

            expect (curve.size() == 40);

            for (const auto& point : curve)
            {
                expect (! std::isnan (point.energy), "no NaN from an all-silent take");
                expectWithinAbsoluteError (point.energy, 1.0f, 1e-6f,
                                           "silence is a flat curve at the floor");
            }
        }

        beginTest ("manual gate above the take's max also yields the flat floor curve");

        {
            const auto quiet = makeEnvelope ({ 0.1f, 0.2f, 0.4f });

            const DynamicsControls everythingGated { 0.5f, 1.0f, 127.0f };
            const auto curve = applyDynamics (quiet, everythingGated);

            expect (curve.size() == 3);

            for (const auto& point : curve)
                expectWithinAbsoluteError (point.energy, 1.0f, 1e-6f,
                                           "an entirely gated take is flat at the floor");
        }

        beginTest ("inverted scale controls are swapped on input");

        {
            const auto envelope = makeEnvelope ({ 0.2f, 1.0f });

            const DynamicsControls inverted { 0.1f, 100.0f, 20.0f };
            const auto curve = applyDynamics (envelope, inverted);

            expect (curve.size() == 2);

            expectWithinAbsoluteError (curve[1].energy, 100.0f, 1e-4f,
                                       "loudest maps to the corrected scaleHigh 100");

            expect (curve[0].energy >= 20.0f && curve[0].energy < 100.0f,
                    "quietest maps inside the swapped range (energy="
                        + juce::String (curve[0].energy) + ")");
        }

        beginTest ("scale controls are clamped to [0, 127]");

        {
            // The 0.05 point sits at/below the gate, so it maps to the
            // clamped scaleLow; the loudest maps to the clamped scaleHigh.
            const auto envelope = makeEnvelope ({ 0.05f, 1.0f });

            const DynamicsControls outOfRange { 0.1f, -50.0f, 200.0f };
            const auto curve = applyDynamics (envelope, outOfRange);

            expectWithinAbsoluteError (curve[0].energy, 0.0f, 1e-4f,
                                       "clamped scaleLow 0 is the floor for gated points");
            expectWithinAbsoluteError (curve[1].energy, 127.0f, 1e-4f,
                                       "clamped scaleHigh 127 is the ceiling of the loudest");
        }

        beginTest ("empty envelope yields an empty curve and a finite gate");

        {
            const std::vector<EnvelopePoint> empty;

            expect (applyDynamics (empty, defaultControls()).empty());
            expect (! std::isnan (autoGateThreshold (empty)));
        }

        beginTest ("mapping is strictly monotonic above the gate");

        {
            const auto envelope = makeEnvelope ({ 0.1f, 0.2f, 0.4f });

            const DynamicsControls fixedGate { 0.05f, 1.0f, 127.0f };
            const auto curve = applyDynamics (envelope, fixedGate);

            expect (curve.size() == 3);
            expect (curve[0].energy < curve[1].energy && curve[1].energy < curve[2].energy,
                    "louder input must map to strictly greater output");
        }
    }
};

static DynamicsMapperTest dynamicsMapperTest;
