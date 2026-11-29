#include <juce_core/juce_core.h>

#include "ARA/ControlStateArchive.h"

class ControlStateArchiveTest : public juce::UnitTest
{
public:
    ControlStateArchiveTest() : juce::UnitTest ("ControlStateArchiveTest") {}

    void runTest() override
    {
        beginTest ("a settings snapshot round-trips through the archive format");

        {
            ControlStateArchive::ControlStateData outData;
            outData.targetCcNumber = 74;
            outData.manualGate = 0.123f;
            outData.scaleLow = 20.0f;
            outData.scaleHigh = 100.0f;
            outData.timelineSelectionStart = 38.0;
            outData.timelineSelectionEnd = 48.0;
            outData.timelineSelectionSet = true;

            juce::MemoryBlock block;

            {
                juce::MemoryOutputStream out (block, false);
                expect (ControlStateArchive::writeControlState (out, outData),
                        "write should succeed");
            }

            juce::MemoryInputStream in (block, true);
            const auto inData = ControlStateArchive::readControlState (in);

            expect (inData.has_value(), "read should return the stored state");
            expectEquals (inData->targetCcNumber, 74, "target CC round-trips");
            expectWithinAbsoluteError (inData->manualGate, 0.123f, 1e-6f, "gate round-trips");
            expectWithinAbsoluteError (inData->scaleLow, 20.0f, 1e-6f, "scale low round-trips");
            expectWithinAbsoluteError (inData->scaleHigh, 100.0f, 1e-6f, "scale high round-trips");
            expectWithinAbsoluteError (inData->timelineSelectionStart, 38.0, 1e-9, "selection start round-trips");
            expectWithinAbsoluteError (inData->timelineSelectionEnd, 48.0, 1e-9, "selection end round-trips");
            expect (inData->timelineSelectionSet, "selection flag round-trips");
        }

        beginTest ("an empty stream restores nothing");

        {
            juce::MemoryInputStream in (juce::MemoryBlock(), true);

            expect (! ControlStateArchive::readControlState (in).has_value(),
                    "no bytes, no state - the caller keeps its defaults");
        }

        beginTest ("a stream with foreign content restores nothing");

        {
            juce::MemoryBlock junk (16, true);   // zeros: no magic, no version

            juce::MemoryInputStream in (junk, true);

            expect (! ControlStateArchive::readControlState (in).has_value(),
                    "foreign bytes must not be interpreted as state");
        }

        beginTest ("a truncated archive restores nothing");

        {
            ControlStateArchive::ControlStateData outData;
            outData.targetCcNumber = 74;

            juce::MemoryBlock block;
            {
                juce::MemoryOutputStream out (block, false);
                ControlStateArchive::writeControlState (out, outData);
            }

            block.setSize (block.getSize() / 2, true);   // cut it in half

            juce::MemoryInputStream in (block, true);

            expect (! ControlStateArchive::readControlState (in).has_value(),
                    "truncated bytes must not be interpreted as state");
        }
    }
};

static ControlStateArchiveTest controlStateArchiveTest;
