#include <cmath>
#include <vector>

#include <juce_core/juce_core.h>

#include "DSP/EnvelopeFollower.h"

namespace
{

constexpr double testSampleRate = 48000.0;
constexpr std::size_t windowSize = 512;
constexpr std::size_t hopSize = 256;

// 5 full sine periods per 512-sample window at 48 kHz: every full window
// contains an integer number of periods, so its RMS is exactly amplitude/sqrt(2).
constexpr double sineFrequencyHz = 5.0 * testSampleRate / static_cast<double> (windowSize); // 468.75 Hz

std::vector<float> makeSine (double frequencyHz, double amplitude, std::size_t numSamples, double sampleRate)
{
    std::vector<float> out (numSamples);

    for (std::size_t i = 0; i < numSamples; ++i)
        out[i] = static_cast<float> (amplitude
                                     * std::sin (2.0 * juce::MathConstants<double>::pi * frequencyHz
                                                 * static_cast<double> (i) / sampleRate));

    return out;
}

} // namespace

class EnvelopeFollowerTest : public juce::UnitTest
{
public:
    EnvelopeFollowerTest() : juce::UnitTest ("EnvelopeFollowerTest") {}

    void runTest() override
    {
        beginTest ("constant-amplitude sine gives the sine's RMS at every point");

        {
            // 47872 = 185*256 + 512: every window (including the last) is a full
            // 512-sample window, so each contains exactly 5 sine periods.
            const auto samples = makeSine (sineFrequencyHz, 0.5, 47872, testSampleRate);
            const auto envelope = computeEnvelope (samples.data(), samples.size(), testSampleRate);

            expect (! envelope.empty());

            for (const auto& point : envelope)
                expect (std::fabs (point.energy - 0.353553f) < 1e-3f,
                        "energy " + juce::String (point.energy) + " should be the sine RMS 0.35355");
        }

        beginTest ("all-zero signal gives zero energy everywhere");

        {
            const std::vector<float> zeros (5000, 0.0f);
            const auto envelope = computeEnvelope (zeros.data(), zeros.size(), testSampleRate);

            expect (! envelope.empty());

            for (const auto& point : envelope)
                expect (point.energy == 0.0f, "energy of silence should be exactly 0");
        }

        beginTest ("silence-to-loud jump rises across the transition window");

        {
            std::vector<float> samples (48000, 0.0f);
            std::fill (samples.begin() + 24000, samples.end(), 0.5f);

            const auto envelope = computeEnvelope (samples.data(), samples.size(), testSampleRate);

            // Windows fully before the jump are silent, windows at/after it are
            // mixed then fully loud; the transition sits at sample 24000, i.e.
            // between window starts 23552 (k=92) and 24064 (k=94).
            const auto startIndexAt = [&] (std::size_t k) { return k * hopSize; };

            for (std::size_t k = 0; k < 92; ++k)
                expect (envelope[k].energy == 0.0f, "window before the jump should be silent");

            for (std::size_t k = 92; k <= 93; ++k)
                expect (envelope[k].energy > 1e-4f && envelope[k].energy < 0.499f,
                        "transition window should be strictly between silence and loud (k="
                            + juce::String (static_cast<int> (k)) + ", energy "
                            + juce::String (envelope[k].energy) + ")");

            for (std::size_t k = 94; k < envelope.size(); ++k)
                expect (std::fabs (envelope[k].energy - 0.5f) < 1e-6f,
                        "window after the jump should be at the loud DC RMS");

            expect (startIndexAt (94) >= 24000, "test layout assumption");
        }

        beginTest ("input shorter than one window yields a single point with the whole-input RMS");

        {
            const std::vector<float> shortInput (300, 0.3f);

            const auto envelope = computeEnvelope (shortInput.data(), shortInput.size(), testSampleRate);

            expect (envelope.size() == 1, "short input should produce exactly one point");
            expectEquals (envelope[0].energy, 0.3f);
        }

        beginTest ("empty input yields an empty envelope");

        {
            const auto envelope = computeEnvelope (nullptr, 0, testSampleRate);
            expect (envelope.empty());
        }

        beginTest ("points sit at window centers spaced by the hop");

        {
            const auto samples = makeSine (sineFrequencyHz, 0.5, 47872, testSampleRate);
            const auto envelope = computeEnvelope (samples.data(), samples.size(), testSampleRate);

            expectEquals (envelope.front().timeSeconds, static_cast<double> (windowSize) / 2.0 / testSampleRate);

            for (std::size_t k = 1; k < envelope.size(); ++k)
                expectWithinAbsoluteError (envelope[k].timeSeconds - envelope[k - 1].timeSeconds,
                                           static_cast<double> (hopSize) / testSampleRate,
                                           1e-12,
                                           "consecutive full windows should be one hop apart");
        }
    }
};

static EnvelopeFollowerTest envelopeFollowerTest;
