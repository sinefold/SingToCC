#include "MidiFileWriter.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace
{

constexpr int ppq = 960;

} // namespace

bool writeCurveToMidiFile (const std::vector<CCEvent>& events,
                           const juce::File& outFile,
                           double bpm)
{
    // juce::FileOutputStream never truncates: on Windows it opens OPEN_ALWAYS
    // and positions at FILE_END, so writing to an existing path APPENDS.
    // REAPER imports the file from the front, so a re-written export kept
    // delivering the first-ever content (live finding 2026-11-29). Remove the
    // old file so the stream starts a fresh one.
    if (outFile.exists() && ! outFile.deleteFile())
        return false;

    // The tempo meta (µs per quarter) and the tick scale must agree exactly,
    // so derive both from the same integer.
    const auto microsecondsPerQuarter =
        (bpm > 0.0) ? juce::roundToInt (60000000.0 / bpm) : 500000;

    const double ticksPerSecond = static_cast<double> (ppq) * 1000000.0
                                  / static_cast<double> (microsecondsPerQuarter);

    juce::MidiMessageSequence sequence;

    // Single tempo meta event at tick 0: timeline-absolute anchoring at the
    // project's own tempo.
    auto tempo = juce::MidiMessage::tempoMetaEvent (microsecondsPerQuarter);
    tempo.setTimeStamp (0.0);
    sequence.addEvent (tempo);

    for (const auto& event : events)
    {
        // Channel 0 (MIDI channel 1); timestamp in ticks.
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
