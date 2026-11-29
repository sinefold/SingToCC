#pragma once

#include <juce_core/juce_core.h>

// Append-only diagnostic log mirrored to %TEMP%/SingToCC-debug.log (the
// spike-log precedent: no debugger needed on the REAPER host machine).
// Every entry is one line, timestamped, so a single Bake + drag cycle tells
// us exactly what the ARA host delivered and what the pipeline produced.
// Plugin-only header (juce_core); the console test runner never includes it.
inline void singToCCLog (const juce::String& message)
{
    const auto logFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("SingToCC-debug.log");

    logFile.appendText (juce::Time::getCurrentTime().formatted ("%H:%M:%S")
                        + "  " + message + juce::newLine);
}
