#include "DocumentController.h"

#include <algorithm>
#include <cmath>
#include <vector>

// ARA factory entry point: the host discovers the plugin's document
// controller specialisation through this global function.
const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<SingToCCDocumentController>();
}

std::vector<std::pair<juce::ARAPlaybackRegion*, SpikeRegionInfo>>
SingToCCDocumentController::getRegionSnapshot() const
{
    const juce::ScopedReadLock scope(regionMapLock);

    std::vector<std::pair<juce::ARAPlaybackRegion*, SpikeRegionInfo>> snapshot;
    snapshot.reserve(regionMap.size());

    for (const auto& [region, info] : regionMap)
        snapshot.emplace_back(region, info);

    return snapshot;
}

juce::int64 SingToCCDocumentController::spikeReadRegionSamples(juce::ARAPlaybackRegion* region)
{
    if (region == nullptr)
        return 0;

    const juce::ScopedReadLock scope(regionMapLock);

    const auto* audioSource = region->getAudioModification()->getAudioSource();
    const auto channels = static_cast<int>(audioSource->getChannelCount());
    const auto samplesToRead = static_cast<juce::int64>(
        std::min<juce::int64>(48000, audioSource->getSampleCount()));

    if (channels <= 0 || samplesToRead <= 0)
        return 0;

    // Fixed one-shot read into a debug buffer (spike-only; replaced by the
    // real analysis pipeline in Task 7).
    std::vector<std::vector<float>> debugBuffer(static_cast<size_t>(channels),
                                                std::vector<float>(static_cast<size_t>(samplesToRead), 0.0f));
    std::vector<void*> channelPointers;
    channelPointers.reserve(debugBuffer.size());
    for (auto& channel : debugBuffer)
        channelPointers.push_back(channel.data());

    ARA::PlugIn::HostAudioReader reader(audioSource);

    if (!reader.readAudioSamples(0, samplesToRead, channelPointers.data()))
        return 0;

    double sumOfSquares = 0.0;
    for (float sample : debugBuffer[0])
        sumOfSquares += static_cast<double>(sample) * static_cast<double>(sample);

    const double rms = std::sqrt(sumOfSquares / static_cast<double>(samplesToRead));
    spikeRmsDb = juce::Decibels::gainToDecibels(static_cast<float>(rms));

    return samplesToRead;
}

bool SingToCCDocumentController::doRestoreObjectsFromStream(juce::ARAInputStream& input,
                                                            const juce::ARARestoreObjectsFilter* /*filter*/)
{
    // Spike: nothing persisted yet.
    juce::ignoreUnused(input);
    return true;
}

bool SingToCCDocumentController::doStoreObjectsToStream(juce::ARAOutputStream& output,
                                                        const juce::ARAStoreObjectsFilter* /*filter*/)
{
    // Spike: nothing persisted yet.
    juce::ignoreUnused(output);
    return true;
}

void SingToCCDocumentController::willBeginEditing(juce::ARADocument*)
{
    regionMapLock.enterWrite();
}

void SingToCCDocumentController::didEndEditing(juce::ARADocument*)
{
    regionMapLock.exitWrite();
}

void SingToCCDocumentController::didAddPlaybackRegionToRegionSequence(juce::ARARegionSequence*,
                                                                      juce::ARAPlaybackRegion* playbackRegion)
{
    updateRegionEntry(playbackRegion);
}

void SingToCCDocumentController::willRemovePlaybackRegionFromRegionSequence(juce::ARARegionSequence*,
                                                                           juce::ARAPlaybackRegion* playbackRegion)
{
    removeRegionEntry(playbackRegion);
}

void SingToCCDocumentController::willDestroyPlaybackRegion(juce::ARAPlaybackRegion* playbackRegion)
{
    removeRegionEntry(playbackRegion);
}

void SingToCCDocumentController::doUpdateAudioSourceContent(juce::ARAAudioSource* audioSource,
                                                           juce::ARAContentUpdateScopes)
{
    // The take was re-recorded or replaced (spec call: notifications trigger
    // re-analysis; Task 7 wires the real dirty-marking).
    juce::Logger::writeToLog("SingToCC: audio source content changed ("
                             + juce::String(audioSource->getSampleCount()) + " samples)");
}

void SingToCCDocumentController::updateRegionEntry(juce::ARAPlaybackRegion* playbackRegion)
{
    auto* audioSource = playbackRegion->getAudioModification()->getAudioSource();

    SpikeRegionInfo info;
    info.sampleCount = audioSource->getSampleCount();
    info.sampleRate = audioSource->getSampleRate();
    info.channelCount = static_cast<int>(audioSource->getChannelCount());

    regionMap[playbackRegion] = info;
}

void SingToCCDocumentController::removeRegionEntry(juce::ARAPlaybackRegion* playbackRegion)
{
    regionMap.erase(playbackRegion);
}
