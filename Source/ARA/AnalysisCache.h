#pragma once

#include <memory>
#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../DSP/EnvelopeFollower.h"
#include "../Midi/CurveToCC.h"

// Opaque identity of an ARA playback region. The plan named a
// "juce::ARA::ARARegionID" key, which does not exist in the ARA SDK, and
// enabling JUCE's ARA plugin classes in the console test runner would pull
// the entire ARA implementation into it. Instead the cache stays free of
// JUCE/ARA types (global constraint's spirit: plain C++ testable without a
// plugin instance) and the document controller adapts juce::ARAPlaybackRegion*
// to this handle at the boundary (see the task ledger rulings).
using RegionKey = const void*;

// Per-region cached state, stored in the ARA document (not host-automatable
// parameters — spec constraint). All times are region-relative seconds,
// taken from the audio source's samples; consumers translate to the
// timeline via the region's playback position.
struct RegionAnalysis
{
    std::vector<EnvelopePoint> rawEnvelope;   // from audio source samples
    std::vector<EnvelopePoint> mappedCurve;   // after applyDynamics (CC units 0..127)
    std::vector<CCEvent> ccEvents;            // rendered bake output
    float currentGate = -1.0f;                // -1 = auto
};

// Thread-safe map of per-region analysis results. Values are immutable
// shared instances: get() hands out a shared_ptr instead of copying, so the
// audio thread can read a baked curve every block without allocating
// (~1 MB per long-take region otherwise).
class AnalysisCache
{
public:
    void store (RegionKey id, RegionAnalysis analysis)
    {
        std::shared_ptr<const RegionAnalysis> shared = std::make_shared<RegionAnalysis> (std::move (analysis));

        const std::lock_guard<std::mutex> lock (mutex);
        entries[id] = std::move (shared);
    }

    // The cached analysis for this region, or null when none is stored.
    // Cheap: an atomic refcount, never a deep copy.
    std::shared_ptr<const RegionAnalysis> get (RegionKey id) const
    {
        const std::lock_guard<std::mutex> lock (mutex);
        const auto entry = entries.find (id);

        return entry == entries.end() ? nullptr : entry->second;
    }

    void invalidate (RegionKey id)
    {
        const std::lock_guard<std::mutex> lock (mutex);
        entries.erase (id);
    }

    void clear()
    {
        const std::lock_guard<std::mutex> lock (mutex);
        entries.clear();
    }

private:
    mutable std::mutex mutex;
    std::unordered_map<RegionKey, std::shared_ptr<const RegionAnalysis>> entries;
};
