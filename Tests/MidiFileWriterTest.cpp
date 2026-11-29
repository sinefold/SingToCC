#include <memory>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include "Midi/CurveToCC.h"
#include "Midi/MidiFileWriter.h"

namespace
{

std::vector<CCEvent> threeEvents()
{
    return { { 0.0, 11, 10 }, { 0.5, 11, 60 }, { 1.5, 11, 127 } };
}

juce::File tempMidiFile (const juce::String& name)
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
}

} // namespace

class MidiFileWriterTest : public juce::UnitTest
{
public:
    MidiFileWriterTest() : juce::UnitTest ("MidiFileWriterTest") {}

    void runTest() override
    {
        beginTest ("a 3-event stream round-trips: count, CC number, channel, values");

        {
            const auto file = tempMidiFile ("SingToCC-MidiFileWriterTest-a.mid");
            file.deleteFile();

            expect (writeCurveToMidiFile (threeEvents(), file), "write should succeed");

            juce::FileInputStream in (file);

            juce::MidiFile midi;
            expect (midi.readFrom (in), "the written file should parse as MIDI");
            expectEquals (midi.getNumTracks(), 1, "format-0 file has a single track");
            expectEquals ((int) midi.getTimeFormat(), 960, "PPQ 960");

            const auto* track = midi.getTrack (0);

            int controllerEvents = 0;
            int tempoEvents = 0;
            int endOfTrackEvents = 0;
            int otherEvents = 0;

            for (int i = 0; i < track->getNumEvents(); ++i)
            {
                const auto* holder = track->getEventPointer (i);
                const auto& message = holder->message;

                if (message.isTempoMetaEvent())
                {
                    ++tempoEvents;
                    expectWithinAbsoluteError (message.getTempoSecondsPerQuarterNote(), 0.5, 1e-9,
                                               "single 120 BPM tempo meta event (0.5 s per quarter)");
                }
                else if (message.isController())
                {
                    ++controllerEvents;
                    expect (message.getControllerNumber() == 11, "CC number round-trips");
                    expect ((message.getRawData()[0] & 0x0f) == 0,
                            "raw channel 0 (MIDI channel 1) round-trips");
                }
                else if (message.isEndOfTrackMetaEvent())
                {
                    ++endOfTrackEvents;   // SMF format furniture added by the writer
                }
                else
                {
                    ++otherEvents;
                }
            }

            expectEquals (controllerEvents, 3, "exactly the three CC events");
            expectEquals (tempoEvents, 1, "exactly the tempo event");
            expectEquals (endOfTrackEvents, 1, "the track-end marker the SMF format requires");
            expectEquals (otherEvents, 0, "no notes, no other meta");

            // Values in order.
            expectEquals ((int) track->getEventPointer (1)->message.getControllerValue(), 10);
            expectEquals ((int) track->getEventPointer (2)->message.getControllerValue(), 60);
            expectEquals ((int) track->getEventPointer (3)->message.getControllerValue(), 127);

            file.deleteFile();
        }

        beginTest ("timeline-absolute timing: 1.5 s lands on tick 2880 within 1 tick");

        {
            const auto file = tempMidiFile ("SingToCC-MidiFileWriterTest-b.mid");
            file.deleteFile();

            expect (writeCurveToMidiFile (threeEvents(), file));

            juce::FileInputStream in (file);

            juce::MidiFile midi;
            expect (midi.readFrom (in));

            const auto* track = midi.getTrack (0);

            // Find the 1.5 s event by value (127) and check its tick position.
            double tick2880 = -1.0;

            for (int i = 0; i < track->getNumEvents(); ++i)
            {
                const auto* holder = track->getEventPointer (i);

                if (holder->message.isController() && holder->message.getControllerValue() == 127)
                    tick2880 = holder->message.getTimeStamp();
            }

            expect (std::abs (tick2880 - 2880.0) <= 1.0,
                    "1.5 s must land on tick 2880 within one tick (got "
                        + juce::String (tick2880) + ")");

            file.deleteFile();
        }

        beginTest ("a non-120 BPM project tempo anchors ticks to the same timeline seconds");

        {
            // At 100 BPM the tempo meta is 600000 µs/quarter (0.6 s/quarter)
            // and ticks/second = 960 * 100/60 = 1600, so the 1.5 s event
            // still lands at 1.5 * 1600 = 2400 ticks — timeline-absolute at
            // the project's own tempo, not a fixed 120 BPM grid.
            const auto file = tempMidiFile ("SingToCC-MidiFileWriterTest-bpm.mid");
            file.deleteFile();

            expect (writeCurveToMidiFile (threeEvents(), file, 100.0));

            juce::FileInputStream in (file);

            juce::MidiFile midi;
            expect (midi.readFrom (in));

            expectEquals (midi.getNumTracks(), 1);
            expectWithinAbsoluteError (midi.getTrack (0)->getEventPointer (0)->message.getTempoSecondsPerQuarterNote(),
                                      0.6, 1e-9,
                                      "the tempo meta must carry the requested BPM");

            const auto* track = midi.getTrack (0);

            double tick2400 = -1.0;

            for (int i = 0; i < track->getNumEvents(); ++i)
            {
                const auto* holder = track->getEventPointer (i);

                if (holder->message.isController() && holder->message.getControllerValue() == 127)
                    tick2400 = holder->message.getTimeStamp();
            }

            expect (std::abs (tick2400 - 2400.0) <= 1.0,
                    "1.5 s at 100 BPM must land on tick 2400 within one tick (got "
                        + juce::String (tick2400) + ")");

            file.deleteFile();
        }

        beginTest ("an empty stream writes a valid file containing only the tempo event");

        {
            const auto file = tempMidiFile ("SingToCC-MidiFileWriterTest-c.mid");
            file.deleteFile();

            expect (writeCurveToMidiFile ({}, file), "empty stream still writes a valid file");

            juce::FileInputStream in (file);

            juce::MidiFile midi;
            expect (midi.readFrom (in), "empty-stream file should parse");

            expectEquals (midi.getTrack (0)->getNumEvents(), 2,
                          "only the tempo event (plus the format's track-end marker)");
            expect (midi.getTrack (0)->getEventPointer (0)->message.isTempoMetaEvent());

            file.deleteFile();
        }

        beginTest ("an unwritable path returns false");

        {
            const auto badPath = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                    .getChildFile ("SingToCC-no-such-dir")
                                    .getChildFile ("curve.mid");

            expect (! writeCurveToMidiFile (threeEvents(), badPath),
                    "a path whose parent directory does not exist must fail");
        }

        beginTest ("re-writing over an existing file replaces it: no stale tail, no append");

        {
            // Regression (live finding 2026-11-29): juce::FileOutputStream on
            // Windows opens OPEN_ALWAYS and positions at FILE_END — writing
            // to an existing path APPENDS. REAPER imports from the front, so
            // every drag handed over the FIRST export ever written, and the
            // plugin looked "stuck". The writer must guarantee a fresh file.
            const auto file = tempMidiFile ("SingToCC-MidiFileWriterTest-rewrite.mid");
            file.deleteFile();

            std::vector<CCEvent> longStream;
            for (int i = 0; i < 100; ++i)
                longStream.push_back ({ 0.025 * (double) i, 11, 64 });

            expect (writeCurveToMidiFile (longStream, file), "the long write should succeed");

            juce::FileInputStream afterLong (file);

            juce::MidiFile longMidi;
            expect (longMidi.readFrom (afterLong));

            int longCount = 0;

            for (int i = 0; i < longMidi.getTrack (0)->getNumEvents(); ++i)
                if (longMidi.getTrack (0)->getEventPointer (i)->message.isController())
                    ++longCount;

            expectEquals (longCount, 100, "sanity: the long write stored 100 events");

            // Now the shorter export to the SAME path.
            expect (writeCurveToMidiFile (threeEvents(), file), "the short write should succeed");

            juce::FileInputStream afterShort (file);

            juce::MidiFile shortMidi;
            expect (shortMidi.readFrom (afterShort), "the rewritten file should parse as MIDI");

            int shortCount = 0;

            for (int i = 0; i < shortMidi.getTrack (0)->getNumEvents(); ++i)
                if (shortMidi.getTrack (0)->getEventPointer (i)->message.isController())
                    ++shortCount;

            expectEquals (shortCount, 3,
                          "the second write must fully replace the first (got "
                              + juce::String (shortCount) + " controller events)");

            file.deleteFile();
        }
    }
};

static MidiFileWriterTest midiFileWriterTest;
