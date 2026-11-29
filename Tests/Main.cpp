#include <iostream>

#include <juce_core/juce_core.h>

namespace
{

struct ConsoleLogger : public juce::Logger
{
    void logMessage(const juce::String& message) override
    {
        std::cout << message << '\n';
    }
};

} // namespace

int main()
{
    ConsoleLogger logger;
    juce::Logger::setCurrentLogger(&logger);

    juce::UnitTestRunner runner;
    runner.runAllTests();

    int totalFailures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        if (const auto* result = runner.getResult(i))
            totalFailures += result->failures;

    juce::Logger::setCurrentLogger(nullptr);

    if (totalFailures > 0)
        std::cout << "\nFAILED: " << totalFailures << " failure(s)\n";

    return totalFailures == 0 ? 0 : 1;
}
