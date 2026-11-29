#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <set>

#include <juce_audio_processors/juce_audio_processors.h>

#include "AnalysisCache.h"

// Analysis-only ARA document controller (spec constraint: the plugin never
// modifies audio, no renderer roles beyond JUCE's defaults).
//
// Owns the analysis pipeline and all user control state (which lives here in
// the ARA document, NOT in host-automatable parameters — spec constraint for
// REAPER's multi-instance hosting).
//
// Threading (per the JUCE ARA example's document-controller rules):
// - Host editing sessions bracket ARA graph callbacks; willBeginEditing /
//   didEndEditing hold a write lock for their duration.
// - bake()/analyzeRegion() take the read lock while traversing the document
//   graph and reading audio source samples, so they never race a host edit.
// - The dirty set has its own mutex; the analysis cache is internally
//   thread-safe.
class SingToCCDocumentController : public juce::ARADocumentControllerSpecialisation
{
public:
    using juce::ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;

    //===----------------------------------------------------------------==//
    // Control state (document-held; editor writes, bake() applies)
    //===----------------------------------------------------------------==//

    int getTargetCcNumber() const noexcept { return targetCcNumber.load (std::memory_order_relaxed); }
    void setTargetCcNumber (int ccNumber);

    // -1 means "auto" (noise-floor estimate per take).
    float getManualGate() const noexcept { return manualGate.load (std::memory_order_relaxed); }
    void setManualGate (float gate);

    float getScaleLow() const noexcept { return scaleLow.load (std::memory_order_relaxed); }
    void setScaleLow (float low);

    float getScaleHigh() const noexcept { return scaleHigh.load (std::memory_order_relaxed); }
    void setScaleHigh (float high);

    // Last-known project tempo (from the playhead during playback/record).
    // Used to anchor the drag-exported .mid to the project's own tempo so the
    // curve stays timeline-absolute at any BPM, not just 120 (spec's tempo
    // call). Defaults to 120 until the transport has run once.
    double getProjectBpm() const noexcept { return projectBpm.load (std::memory_order_relaxed); }
    void setProjectBpm (double bpm) noexcept
    {
        if (bpm > 0.0)
            projectBpm.store (bpm, std::memory_order_relaxed);
    }

    //===----------------------------------------------------------------==//
    // Analysis pipeline
    //===----------------------------------------------------------------==//

    const AnalysisCache& getAnalysisCache() const noexcept { return cache; }

    // The region's cached analysis as a shared immutable instance (cheap for
    // realtime readers — no deep copies), or null when none is stored.
    std::shared_ptr<const RegionAnalysis> getRegionAnalysis (juce::ARAPlaybackRegion* region) const
    {
        return cache.get (regionKey (region));
    }

    // Re-runs analyzeRegion for all dirty regions using the current control
    // state (the explicit re-scan the spec calls for). Call from the editor
    // thread, e.g. the Bake button.
    void bake();

    // Reads the region's audio source samples (via the host audio access
    // interface), fills rawEnvelope, auto-gates, applies DynamicsControls,
    // renders ccEvents, stores in the cache. Call on the ARA/editor thread.
    void analyzeRegion (juce::ARAPlaybackRegion* region);

    // Document-graph read lock, for consumers that must never block (the
    // processor's audio-thread emission, Task 8): hold a
    // juce::ScopedTryReadLock and skip work if it fails; document-graph
    // reads are safe while it is held.
    juce::ReadWriteLock& getDocumentReadLock() noexcept { return documentLock; }

    // v1 region selection: the document's first playback region (the
    // single-take workflow — the user works one take at a time; see the
    // task ledger ruling). Returns null when the document has no regions.
    // Editor-thread use; takes the document read lock.
    juce::ARAPlaybackRegion* getFirstPlaybackRegion();

    // All playback regions in the document, for the drag export (each piece
    // of a split item is a region and carries its own baked curve).
    // Editor-thread use; takes the document read lock.
    std::vector<juce::ARAPlaybackRegion*> getPlaybackRegions();

protected:
    // ARADocumentControllerSpecialisation archiving pure virtuals: nothing
    // persisted yet (control state is document-held in memory for v1).
    bool doRestoreObjectsFromStream (juce::ARAInputStream& input,
                                     const juce::ARARestoreObjectsFilter* filter) override;
    bool doStoreObjectsToStream (juce::ARAOutputStream& output,
                                 const juce::ARAStoreObjectsFilter* filter) override;

    // Host editing-session guard around the document graph.
    void willBeginEditing (juce::ARADocument* document) override;
    void didEndEditing (juce::ARADocument* document) override;

    // Region lifecycle: new regions are dirty; removed/destroyed regions are
    // dropped from the cache.
    void didAddPlaybackRegionToRegionSequence (juce::ARARegionSequence* regionSequence,
                                                juce::ARAPlaybackRegion* playbackRegion) override;
    void willRemovePlaybackRegionFromRegionSequence (juce::ARARegionSequence* regionSequence,
                                                     juce::ARAPlaybackRegion* playbackRegion) override;
    void willDestroyPlaybackRegion (juce::ARAPlaybackRegion* playbackRegion) override;

    // Content changed within an existing region (e.g. take edits).
    void didUpdatePlaybackRegionContent (juce::ARAPlaybackRegion* playbackRegion,
                                         juce::ARAContentUpdateScopes scopeFlags) override;

    // The take was re-recorded/replaced: every region on this source is stale
    // (spec call: notifications trigger re-analysis).
    void doUpdateAudioSourceContent (juce::ARAAudioSource* audioSource,
                                     juce::ARAContentUpdateScopes scopeFlags) override;

private:
    static RegionKey regionKey (juce::ARAPlaybackRegion* region) noexcept
    {
        return static_cast<RegionKey> (region);
    }

    void markRegionDirty (juce::ARAPlaybackRegion* region);
    void markAllRegionsDirty();
    void forgetRegion (juce::ARAPlaybackRegion* region);

    std::atomic<int> targetCcNumber { 11 };
    std::atomic<float> manualGate { -1.0f };
    std::atomic<float> scaleLow { 1.0f };
    std::atomic<float> scaleHigh { 127.0f };
    std::atomic<double> projectBpm { 120.0 };

    AnalysisCache cache;

    std::mutex dirtyMutex;
    std::set<juce::ARAPlaybackRegion*> dirtyRegions;

    juce::ReadWriteLock documentLock;
};
