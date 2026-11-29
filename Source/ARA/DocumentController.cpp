#include "DocumentController.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "../DSP/DynamicsMapper.h"
#include "../DSP/EnvelopeFollower.h"
#include "../Midi/CurveToCC.h"

// ARA factory entry point: the host discovers the plugin's document
// controller specialisation through this global function.
const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<SingToCCDocumentController>();
}

//===---------------------------------------------------------------------===//
// Control state
//===---------------------------------------------------------------------===//

void SingToCCDocumentController::setTargetCcNumber (int ccNumber)
{
    targetCcNumber.store (ccNumber, std::memory_order_relaxed);

    // A new target CC invalidates every rendered bake (spec decision: no live
    // update — the Bake button applies).
    markAllRegionsDirty();
}

void SingToCCDocumentController::setManualGate (float gate)
{
    manualGate.store (gate, std::memory_order_relaxed);
    markAllRegionsDirty();
}

void SingToCCDocumentController::setScaleLow (float low)
{
    scaleLow.store (low, std::memory_order_relaxed);
    markAllRegionsDirty();
}

void SingToCCDocumentController::setScaleHigh (float high)
{
    scaleHigh.store (high, std::memory_order_relaxed);
    markAllRegionsDirty();
}

//===---------------------------------------------------------------------===//
// Analysis pipeline
//===---------------------------------------------------------------------===//

void SingToCCDocumentController::bake()
{
    // Exclude concurrent host edits while we walk the document graph.
    const juce::ScopedReadLock documentGuard (documentLock);

    // Snapshot the dirty set.
    std::vector<juce::ARAPlaybackRegion*> toAnalyze;

    {
        const std::lock_guard<std::mutex> dirtyGuard (dirtyMutex);
        toAnalyze.assign (dirtyRegions.begin(), dirtyRegions.end());
    }

    for (auto* region : toAnalyze)
        analyzeRegion (region);
}

void SingToCCDocumentController::analyzeRegion (juce::ARAPlaybackRegion* region)
{
    if (region == nullptr)
        return;

    // Exclude concurrent host edits for the duration of the graph read +
    // sample read (safe to re-enter when called from bake(), which already
    // holds the read lock: juce::ReadWriteLock allows nested readers).
    const juce::ScopedReadLock documentGuard (documentLock);

    auto* audioSource = region->getAudioModification()->getAudioSource();

    const auto sampleCount = static_cast<juce::int64> (audioSource->getSampleCount());
    const auto sampleRate = audioSource->getSampleRate();
    const auto channelCount = static_cast<int> (audioSource->getChannelCount());

    // The region references a span of its audio source; the analysis scope is
    // that span (per-piece scope, spec decision: splitting the audio item
    // makes each piece normalize over itself).
    const auto startSample = std::clamp<juce::int64> (region->getStartInAudioModificationSamples(),
                                                      0, sampleCount);
    const auto endSample = std::clamp<juce::int64> (region->getEndInAudioModificationSamples(),
                                                    startSample, sampleCount);
    const auto numSamples = endSample - startSample;

    RegionAnalysis analysis;

    if (channelCount <= 0 || numSamples <= 0)
    {
        // Degenerate region: an empty (but present) analysis, never a crash
        // (Review Focus 4).
        cache.store (regionKey (region), std::move (analysis));
        return;
    }

    // Random-access read of the region's samples through the host audio
    // access interface (ARA analysis channel, per spec constraint).
    std::vector<std::vector<float>> channels (static_cast<std::size_t> (channelCount),
                                              std::vector<float> (static_cast<std::size_t> (numSamples), 0.0f));
    std::vector<void*> channelPointers;
    channelPointers.reserve (channels.size());

    for (auto& channel : channels)
        channelPointers.push_back (channel.data());

    ARA::PlugIn::HostAudioReader reader (audioSource);

    if (!reader.readAudioSamples (startSample, numSamples, channelPointers.data()))
    {
        // Read failed (e.g. sample access disabled) — keep the region dirty so
        // a later bake retries it.
        markRegionDirty (region);
        return;
    }

    // Mix down to mono (the singing is a monophonic performance, spec).
    std::vector<float> mono (static_cast<std::size_t> (numSamples), 0.0f);

    for (const auto& channel : channels)
        for (std::size_t i = 0; i < mono.size(); ++i)
            mono[i] += channel[i];

    const float channelScale = 1.0f / static_cast<float> (channelCount);

    for (auto& sample : mono)
        sample *= channelScale;

    // Envelope -> gate -> normalize -> scale -> CC events (Tasks 3-5).
    analysis.rawEnvelope = computeEnvelope (mono.data(), mono.size(), sampleRate);

    const DynamicsControls controls { getManualGate(), getScaleLow(), getScaleHigh() };

    // Record the gate that was actually in effect: the computed noise-floor
    // estimate for auto, the manual value otherwise.
    const auto effectiveGate = (controls.gateThreshold < 0.0f)
                                   ? autoGateThreshold (analysis.rawEnvelope)
                                   : controls.gateThreshold;

    analysis.currentGate = effectiveGate;
    analysis.mappedCurve = applyDynamics (analysis.rawEnvelope, { effectiveGate, getScaleLow(), getScaleHigh() });
    analysis.ccEvents = renderCCEvents (analysis.mappedCurve, getTargetCcNumber());

    cache.store (regionKey (region), std::move (analysis));

    {
        const std::lock_guard<std::mutex> dirtyGuard (dirtyMutex);
        dirtyRegions.erase (region);
    }
}

//===---------------------------------------------------------------------===//
// Archiving (nothing persisted for v1)
//===---------------------------------------------------------------------===//

bool SingToCCDocumentController::doRestoreObjectsFromStream (juce::ARAInputStream& input,
                                                             const juce::ARARestoreObjectsFilter* /*filter*/)
{
    juce::ignoreUnused (input);
    return true;
}

bool SingToCCDocumentController::doStoreObjectsToStream (juce::ARAOutputStream& output,
                                                        const juce::ARAStoreObjectsFilter* /*filter*/)
{
    juce::ignoreUnused (output);
    return true;
}

//===---------------------------------------------------------------------===//
// Document editing guard
//===---------------------------------------------------------------------===//

void SingToCCDocumentController::willBeginEditing (juce::ARADocument*)
{
    documentLock.enterWrite();
}

void SingToCCDocumentController::didEndEditing (juce::ARADocument*)
{
    documentLock.exitWrite();
}

//===---------------------------------------------------------------------===//
// Dirty-marking on ARA notifications
//===---------------------------------------------------------------------===//

void SingToCCDocumentController::didAddPlaybackRegionToRegionSequence (juce::ARARegionSequence*,
                                                                       juce::ARAPlaybackRegion* playbackRegion)
{
    markRegionDirty (playbackRegion);
}

void SingToCCDocumentController::willRemovePlaybackRegionFromRegionSequence (juce::ARARegionSequence*,
                                                                            juce::ARAPlaybackRegion* playbackRegion)
{
    forgetRegion (playbackRegion);
}

void SingToCCDocumentController::willDestroyPlaybackRegion (juce::ARAPlaybackRegion* playbackRegion)
{
    forgetRegion (playbackRegion);
}

void SingToCCDocumentController::didUpdatePlaybackRegionContent (juce::ARAPlaybackRegion* playbackRegion,
                                                                juce::ARAContentUpdateScopes)
{
    markRegionDirty (playbackRegion);
}

void SingToCCDocumentController::doUpdateAudioSourceContent (juce::ARAAudioSource* audioSource,
                                                             juce::ARAContentUpdateScopes)
{
    // Re-recorded/replaced audio: every region built on this source is stale.
    const std::lock_guard<std::mutex> dirtyGuard (dirtyMutex);

    for (auto* modification : audioSource->getAudioModifications())
        for (auto* playbackRegion : modification->getPlaybackRegions())
            dirtyRegions.insert (playbackRegion);
}

//===---------------------------------------------------------------------===//
// Internals
//===---------------------------------------------------------------------===//

void SingToCCDocumentController::markRegionDirty (juce::ARAPlaybackRegion* region)
{
    if (region == nullptr)
        return;

    const std::lock_guard<std::mutex> dirtyGuard (dirtyMutex);
    dirtyRegions.insert (region);
}

void SingToCCDocumentController::markAllRegionsDirty()
{
    // Walk the document graph (read-locked against concurrent host edits).
    const juce::ScopedReadLock documentGuard (documentLock);

    if (auto* document = getDocument())
    {
        const std::lock_guard<std::mutex> dirtyGuard (dirtyMutex);

        for (auto* regionSequence : document->getRegionSequences())
            for (auto* playbackRegion : regionSequence->getPlaybackRegions())
                dirtyRegions.insert (playbackRegion);
    }
}

void SingToCCDocumentController::forgetRegion (juce::ARAPlaybackRegion* region)
{
    if (region == nullptr)
        return;

    {
        const std::lock_guard<std::mutex> dirtyGuard (dirtyMutex);
        dirtyRegions.erase (region);
    }

    cache.invalidate (regionKey (region));
}

juce::ARAPlaybackRegion* SingToCCDocumentController::getFirstPlaybackRegion()
{
    auto regions = getPlaybackRegions();

    return regions.empty() ? nullptr : regions.front();
}

std::vector<juce::ARAPlaybackRegion*> SingToCCDocumentController::getPlaybackRegions()
{
    std::vector<juce::ARAPlaybackRegion*> regions;

    const juce::ScopedReadLock documentGuard (documentLock);

    if (auto* document = getDocument())
    {
        for (auto* regionSequence : document->getRegionSequences())
            for (auto* playbackRegion : regionSequence->getPlaybackRegions())
                regions.push_back (playbackRegion);
    }

    return regions;
}
