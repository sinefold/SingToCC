#include <memory>
#include <vector>

#include <juce_core/juce_core.h>

#include "ARA/AnalysisCache.h"

namespace
{

// The cache keys are opaque region handles — no ARA host objects are needed,
// so stable dummy addresses stand in for regions.
RegionKey fakeRegion (void* storage)
{
    return storage;
}

RegionAnalysis sampleAnalysis (float gate)
{
    RegionAnalysis analysis;
    analysis.rawEnvelope = { { 0.0, 0.05f }, { 0.1, 0.4f } };
    analysis.mappedCurve = { { 0.0, 1.0f }, { 0.1, 90.0f } };
    analysis.ccEvents = { { 0.0, 11, 1 }, { 0.025, 11, 3 }, { 0.05, 11, 17 } };
    analysis.currentGate = gate;
    return analysis;
}

bool matchesSampleAnalysis (const RegionAnalysis& analysis)
{
    return analysis.rawEnvelope.size() == 2
           && analysis.mappedCurve.size() == 2
           && analysis.ccEvents.size() == 3
           && analysis.ccEvents[2].value == (uint8_t) 17;
}

} // namespace

class AnalysisCacheTest : public juce::UnitTest
{
public:
    AnalysisCacheTest() : juce::UnitTest ("AnalysisCacheTest") {}

    void runTest() override
    {
        char storageA[64];
        char storageB[64];

        auto* regionA = fakeRegion (storageA);
        auto* regionB = fakeRegion (storageB);

        beginTest ("store/get round-trip returns the stored analysis");

        {
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));

            const auto fetched = cache.get (regionA);

            expect (fetched != nullptr, "a stored region must be retrievable");
            expect (matchesSampleAnalysis (*fetched));
            expectWithinAbsoluteError (fetched->currentGate, 0.05f, 1e-7f);
        }

        beginTest ("repeated gets share one immutable instance — no per-block copies for realtime readers");

        {
            // The audio thread reads the cached analysis every processBlock:
            // repeated gets must hand out the same shared instance instead of
            // deep-copying ~1 MB of envelope/curve/event data per block.
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));

            const auto first = cache.get (regionA);
            const auto second = cache.get (regionA);

            expect (first != nullptr && second != nullptr);
            expect (first.get() == second.get(),
                    "cache gets must not copy the stored analysis");
        }

        beginTest ("get on a missing key returns null");

        {
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));

            expect (cache.get (regionB) == nullptr, "unstored region must yield null");
        }

        beginTest ("invalidate removes one key only");

        {
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));
            cache.store (regionB, sampleAnalysis (-1.0f));

            cache.invalidate (regionA);

            expect (cache.get (regionA) == nullptr, "invalidated region must be gone");
            expect (cache.get (regionB) != nullptr, "other regions must survive an invalidate");
        }

        beginTest ("clear empties the cache");

        {
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));
            cache.store (regionB, sampleAnalysis (-1.0f));

            cache.clear();

            expect (cache.get (regionA) == nullptr);
            expect (cache.get (regionB) == nullptr);
        }
    }
};

static AnalysisCacheTest analysisCacheTest;
