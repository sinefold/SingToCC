#pragma once

#include <cstdint>
#include <optional>

#include <juce_core/juce_core.h>

// Serializable snapshot of the document-held control state (target CC,
// gate, scale, timeline selection), exchanged through the ARA document
// archive (doStoreObjectsToStream / doRestoreObjectsFromStream) so the
// user's settings survive project save/load. Live finding 2026-11-29: the
// chosen CC kept resetting to the default after each REAPER restart,
// because the ARA document (and with it all control state) is rebuilt per
// session and v1 archived nothing.
//
// Header-only, juce_core types only, so the console test runner exercises
// the round-trip without a plugin instance.

namespace ControlStateArchive
{

struct ControlStateData
{
    int targetCcNumber = 1;
    float manualGate = -1.0f;        // -1 = auto
    float scaleLow = 1.0f;
    float scaleHigh = 127.0f;
    double timelineSelectionStart = 0.0;
    double timelineSelectionEnd = 0.0;
    bool timelineSelectionSet = false;
};

constexpr std::uint32_t magic  { 0x53544343 };   // "STCC"
constexpr std::uint32_t formatVersion { 1 };

// Writes the snapshot; false when the stream rejects the bytes.
inline bool writeControlState (juce::OutputStream& out, const ControlStateData& data)
{
    // int32: magic, version, target CC, three floats as int-primed fields
    // below; doubles for the selection seconds; int32 for the selection
    // flag (fixed-width, so the reader can pre-validate the length).
    if (! out.writeInt ((int) magic))
        return false;

    if (! out.writeInt ((int) formatVersion))
        return false;

    if (! out.writeInt (data.targetCcNumber))
        return false;

    if (! out.writeFloat (data.manualGate))
        return false;

    if (! out.writeFloat (data.scaleLow))
        return false;

    if (! out.writeFloat (data.scaleHigh))
        return false;

    if (! out.writeDouble (data.timelineSelectionStart))
        return false;

    if (! out.writeDouble (data.timelineSelectionEnd))
        return false;

    if (! out.writeInt (data.timelineSelectionSet ? 1 : 0))
        return false;

    return true;
}

// Reads a snapshot written by writeControlState; nothing when the stream
// is foreign, truncated or of an unknown format version (the caller then
// keeps its defaults rather than guessing).
inline std::optional<ControlStateData> readControlState (juce::InputStream& in)
{
    // magic + version + cc + gate + low + high (6 x int32-sized) +
    // two doubles + one int32 flag.
    constexpr auto expectedBytes = 6 * 4 + 2 * 8 + 4;

    if (in.getNumBytesRemaining() < expectedBytes)
        return {};

    if (in.readInt() != (int) magic || in.readInt() != (int) formatVersion)
        return {};

    ControlStateData data;

    data.targetCcNumber        = in.readInt();
    data.manualGate             = in.readFloat();
    data.scaleLow               = in.readFloat();
    data.scaleHigh              = in.readFloat();
    data.timelineSelectionStart = in.readDouble();
    data.timelineSelectionEnd    = in.readDouble();
    data.timelineSelectionSet   = (in.readInt() != 0);

    return data;
}

} // namespace ControlStateArchive
