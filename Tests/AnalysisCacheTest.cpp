#include <optional>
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

            expect (fetched.has_value(), "a stored region must be retrievable");
            expect (matchesSampleAnalysis (*fetched));
            expectWithinAbsoluteError (fetched->currentGate, 0.05f, 1e-7f);
        }

        beginTest ("get on a missing key returns nullopt");

        {
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));

            expect (! cache.get (regionB).has_value(), "unstored region must yield nullopt");
        }

        beginTest ("invalidate removes one key only");

        {
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));
            cache.store (regionB, sampleAnalysis (-1.0f));

            cache.invalidate (regionA);

            expect (! cache.get (regionA).has_value(), "invalidated region must be gone");
            expect (cache.get (regionB).has_value(), "other regions must survive an invalidate");
        }

        beginTest ("clear empties the cache");

        {
            AnalysisCache cache;
            cache.store (regionA, sampleAnalysis (0.05f));
            cache.store (regionB, sampleAnalysis (-1.0f));

            cache.clear();

            expect (! cache.get (regionA).has_value());
            expect (! cache.get (regionB).has_value());
        }
    }
};

static AnalysisCacheTest analysisCacheTest;
