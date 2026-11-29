#pragma once

#include <map>
#include <utility>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

// Spike-only per-region record (Task 2): replaced by the real analysis
// pipeline's RegionAnalysis in Task 7.
struct SpikeRegionInfo
{
    juce::int64 sampleCount = 0;
    double sampleRate = 0.0;
    int channelCount = 0;
};

// Analysis-only ARA document controller (spec constraint: the plugin never
// modifies audio and provides no renderer roles beyond JUCE's defaults).
//
// Maintains a playback-region info map. ARA model-graph callbacks arrive
// inside host editing sessions, which willBeginEditing/didEndEditing guard
// with a write lock; readers (processBlock, editor) take the read lock.
//
// Note: the plan's "juce::ARARegionID" key does not exist in the ARA SDK
// (ARA regions carry no IDs); the region pointer is the ARA model-graph
// identity instead (see the task ledger ruling).
class SingToCCDocumentController : public juce::ARADocumentControllerSpecialisation
{
public:
    using juce::ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;

    // Snapshot of the current region map, guarded against concurrent edits.
    std::vector<std::pair<juce::ARAPlaybackRegion*, SpikeRegionInfo>> getRegionSnapshot() const;

    // Spike-only (Task 2, throwaway): one-shot read of the region's audio
    // source through the host audio access interface, proving ARA
    // random-access reads. Returns the number of samples read (0 on failure).
    juce::int64 spikeReadRegionSamples(juce::ARAPlaybackRegion* region);

    // RMS over the last spike read's first channel, in dB (spike logging).
    float getSpikeRmsDb() const { return spikeRmsDb; }

protected:
    // ARADocumentControllerSpecialisation pure virtuals: no document state to
    // persist yet (Task 7 adds the real cache).
    bool doRestoreObjectsFromStream(juce::ARAInputStream& input,
                                    const juce::ARARestoreObjectsFilter* filter) override;
    bool doStoreObjectsToStream(juce::ARAOutputStream& output,
                                const juce::ARAStoreObjectsFilter* filter) override;

    // Host editing-session guard around the region map.
    void willBeginEditing(juce::ARADocument* document) override;
    void didEndEditing(juce::ARADocument* document) override;

    // Region map maintenance (called inside editing sessions).
    void didAddPlaybackRegionToRegionSequence(juce::ARARegionSequence* regionSequence,
                                              juce::ARAPlaybackRegion* playbackRegion) override;
    void willRemovePlaybackRegionFromRegionSequence(juce::ARARegionSequence* regionSequence,
                                                    juce::ARAPlaybackRegion* playbackRegion) override;
    void willDestroyPlaybackRegion(juce::ARAPlaybackRegion* playbackRegion) override;

    // Re-recording notification (spec call: re-analyze on content updates).
    void doUpdateAudioSourceContent(juce::ARAAudioSource* audioSource,
                                    juce::ARAContentUpdateScopes scopeFlags) override;

private:
    void updateRegionEntry(juce::ARAPlaybackRegion* playbackRegion);
    void removeRegionEntry(juce::ARAPlaybackRegion* playbackRegion);

    std::map<juce::ARAPlaybackRegion*, SpikeRegionInfo> regionMap;
    juce::ReadWriteLock regionMapLock;

    float spikeRmsDb = -100.0f;
};
