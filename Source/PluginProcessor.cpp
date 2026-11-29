#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "Midi/PlaybackScheduler.h"

SingToCCAudioProcessor::SingToCCAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
}

SingToCCAudioProcessor::~SingToCCAudioProcessor() = default;

void SingToCCAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    prepareToPlayForARA(sampleRate, samplesPerBlock, getMainBusNumOutputChannels(), getProcessingPrecision());
}

void SingToCCAudioProcessor::releaseResources()
{
    releaseResourcesForARA();
}

void SingToCCAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiBuffer)
{
    juce::ScopedNoDenormals noDenormals;

    const auto position = getPlayHead()->getPosition();

    // With no ARA renderers implemented, processBlockForARA traverses the
    // instance roles without touching the buffer; the bypassed fallback
    // passes audio through unchanged (analysis-only, spec constraint).
    if (!processBlockForARA(buffer, isRealtime(), getPlayHead()))
        processBlockBypassed(buffer, midiBuffer);

    if (position.hasValue())
    {
        // Track the project tempo so the .mid export can anchor to it (the
        // transport has run by the time anything is worth exporting: the
        // workflow itself is sing-along). No parameter reads — state comes
        // from the document (spec constraint).
        if (const auto bpm = position->getBpm(); bpm.hasValue())
            if (auto* document = getSingToCCDocumentController())
                document->setProjectBpm(*bpm);

        // MIDI-out emission of the baked curve: only while the transport runs.
        if (position->getIsPlaying())
            emitBakedCurve(*position, buffer.getNumSamples(), midiBuffer);
    }
}

void SingToCCAudioProcessor::emitBakedCurve(const juce::AudioPlayHead::PositionInfo& position,
                                             int numSamples,
                                             juce::MidiBuffer& midiBuffer)
{
    // Only the playback-renderer instance emits (REAPER multi-instance
    // hosting: each instance covers its own regions — no double emission).
    auto* playbackRenderer = getPlaybackRenderer();

    if (playbackRenderer == nullptr)
        return;

    auto* rawDocumentController = ARA::PlugIn::PlugInExtension::getDocumentController();

    if (rawDocumentController == nullptr)
        return;

    auto* documentController =
        juce::ARADocumentControllerSpecialisation::getSpecialisedDocumentController<SingToCCDocumentController>(
            rawDocumentController);

    if (documentController == nullptr)
        return;

    // Never block the audio thread on a host edit: skip this block's emission.
    const juce::ScopedTryReadLock documentGuard (documentController->getDocumentReadLock());

    if (! documentGuard.isLocked())
        return;

    const auto sampleRate = getSampleRate();

    if (sampleRate <= 0.0)
        return;

    const auto blockStartSeconds = position.getTimeInSeconds().orFallback(0.0);
    const auto blockEndSeconds = blockStartSeconds + static_cast<double>(numSamples) / sampleRate;

    for (auto* region : playbackRenderer->getPlaybackRegions())
    {
        // The region's span on the playback timeline.
        const auto regionStart = region->getStartInPlaybackTime();
        const auto regionEnd = region->getEndInPlaybackTime();

        // Intersect this block's window with the region's span.
        const auto windowStart = std::max(blockStartSeconds, regionStart);
        const auto windowEnd = std::min(blockEndSeconds, regionEnd);

        if (windowEnd <= windowStart)
            continue;

        // Skip when the cache has no baked curve for this region. The shared
        // instance is read in place — no per-block copies on the audio thread.
        const auto analysis = documentController->getRegionAnalysis(region);

        if (analysis == nullptr)
            continue;

        // Query in region-relative time (the cache is region-relative), then
        // translate to timeline-absolute for the sample offsets.
        const auto due =
            eventsInWindow(analysis->ccEvents, windowStart - regionStart, windowEnd - regionStart);

        for (const auto& event : due)
        {
            const auto eventTimeSeconds = regionStart + event.timeSeconds;
            const auto offsetSamples =
                juce::roundToInt((eventTimeSeconds - blockStartSeconds) * sampleRate);

            // Keep the event inside this block's buffer.
            if (offsetSamples < 0 || offsetSamples >= numSamples)
                continue;

            // JUCE channel 1 == raw MIDI channel 0 (the .mid writer's channel).
            midiBuffer.addEvent(
                juce::MidiMessage::controllerEvent(1, event.ccNumber, event.value),
                offsetSamples);
        }
    }
}

juce::AudioProcessorEditor* SingToCCAudioProcessor::createEditor()
{
    return new SingToCCAudioProcessorEditor(*this);
}

SingToCCDocumentController* SingToCCAudioProcessor::getSingToCCDocumentController() const
{
    auto* rawDocumentController = ARA::PlugIn::PlugInExtension::getDocumentController();

    if (rawDocumentController == nullptr)
        return nullptr;

    return juce::ARADocumentControllerSpecialisation
        ::getSpecialisedDocumentController<SingToCCDocumentController>(rawDocumentController);
}

bool SingToCCAudioProcessor::hasEditor() const { return true; }

const juce::String SingToCCAudioProcessor::getName() const { return JucePlugin_Name; }

bool SingToCCAudioProcessor::acceptsMidi() const { return false; }

// The plugin emits the baked curve as legacy MIDI CC out events (spec).
bool SingToCCAudioProcessor::producesMidi() const { return true; }

bool SingToCCAudioProcessor::isMidiEffect() const { return false; }

double SingToCCAudioProcessor::getTailLengthSeconds() const
{
    double tail = 0.0;
    if (getTailLengthSecondsForARA(tail))
        return tail;

    return 0.0;
}

int SingToCCAudioProcessor::getNumPrograms() { return 1; }

int SingToCCAudioProcessor::getCurrentProgram() { return 0; }

void SingToCCAudioProcessor::setCurrentProgram(int index) { juce::ignoreUnused(index); }

const juce::String SingToCCAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void SingToCCAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void SingToCCAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ignoreUnused(destData);
}

void SingToCCAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    juce::ignoreUnused(data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SingToCCAudioProcessor();
}
