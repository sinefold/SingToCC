#include "MidiFileWriter.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace
{

constexpr int ppq = 960;
constexpr double microsecondsPerQuarter = 500000.0;   // 120 BPM
constexpr double ticksPerSecond = ppq / (microsecondsPerQuarter / 1'000'000.0);   // 1920

} // namespace

bool writeCurveToMidiFile (const std::vector<CCEvent>& events,
                           const juce::File& outFile)
{
    juce::MidiMessageSequence sequence;

    // Single tempo meta event at tick 0: timeline-absolute anchoring.
    auto tempo = juce::MidiMessage::tempoMetaEvent ((int) microsecondsPerQuarter);
    tempo.setTimeStamp (0.0);
    sequence.addEvent (tempo);

    for (const auto& event : events)
    {
        // Channel 0 (MIDI channel 1); timestamp in ticks == seconds * 1920.
        auto message = juce::MidiMessage::controllerEvent (0, event.ccNumber, event.value);
        message.setTimeStamp (event.timeSeconds * ticksPerSecond);
        sequence.addEvent (message);
    }

    juce::MidiFile midiFile;
    midiFile.setTicksPerQuarterNote (ppq);
    midiFile.addTrack (sequence);

    juce::FileOutputStream out (outFile);

    if (! out.openedOk())
        return false;

    if (! midiFile.writeTo (out, 0))   // format-0: single track
        return false;

    out.flush();

    return out.getStatus().ok();
}
