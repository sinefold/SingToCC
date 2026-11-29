#include <juce_core/juce_core.h>

// Trivial test proving the console test harness runs.
class DummyTest : public juce::UnitTest
{
public:
    DummyTest() : juce::UnitTest("DummyTest") {}

    void runTest() override
    {
        // JUCE requires beginTest() before any expect(): the runner's result
        // entry is created there (expect() without it dereferences null).
        beginTest("harness runs");

        expect(true);
    }
};

static DummyTest dummyTest;
