# ARA Spike Findings — 2026-11-29

Closes the spec's open risk on the **analysis side**: an analysis-only JUCE ARA2
VST3 is recognized by REAPER and can read the sung audio's samples through the
ARA host audio access interface.

Plugin under test: `SingToCC.vst3` (JUCE 8.0.9, VST3 + `IS_ARA_EFFECT TRUE`,
archive ID `com.berlinkeymaps.singtocc.v1` — since renamed to
`com.sinefold.singtocc.v1` by the 2026-11-29 Sinefold rebrand), deployed to
`C:\Program Files\Common Files\VST3\` and scanned by REAPER 7.84
(portable, `F:\OneDrive\ReaperPortableInstall`).

## Checklist results

| Check | Result |
|---|---|
| REAPER recognizes the plugin as ARA / forces it first-in-chain | **Pass** — with another FX in the chain, REAPER keeps SingToCC at position 1 and it cannot be reordered below. |
| No crash on insert, transport play, item split, item delete, take switch | **Pass** — exercised live, no crash or hang. |
| ARA random-access sample read works | **Pass** — spike log received the region (183673 and 209016 samples @ 48 kHz, 1 channel, two separate takes) and `HostAudioReader::readAudioSamples` returned 48000 real samples per read (first-channel RMS −60.5 dB and −33.9 dB — actual audio content, not silence). |

The spike log is mirrored to `%TEMP%\SingToCC-spike.log` (juce::Logger output
plus file) so no debugger is needed to confirm reads.

## Observed host behavior and corrections to the spec's research

- **REAPER's FX browser shows no "ARA badge".** ARA capability is not displayed
  in the browser; the observable ARA tells are (a) the preference
  *Options → Preferences → Plug-ins → "Enable ARA for VST3 plug-ins that
  support it"* (already enabled on this machine — without it REAPER never
  delivers ARA regions), and (b) the forced first-in-chain position, which we
  verified directly. The spec's checklist wording ("ARA badge") overstated the
  browser behavior; recognition itself is proven.
- **REAPER delivered the ARA document graph as expected**: one playback region
  per recorded take, attached to the region sequence, with correct
  `getSampleCount()` / `getSampleRate()` / `getChannelCount()` from the audio
  source. A re-record produced a new region and a
  `doUpdateAudioSourceContent` notification (the re-analysis hook the spec
  calls for).
- **Multi-instance hosting** (spec constraint): REAPER instantiates the plugin
  per role (editor view/renderer plus playback renderers). Analysis state
  correctly lives in the document controller, which is shared across
  instances — no host-automation path is needed or used.
- **Audio pass-through**: with no ARA renderer roles implemented,
  `processBlockForARA` leaves the buffer untouched and the bypassed fallback
  passes audio through unchanged — analysis-only behavior confirmed (the
  singing track still sounds normal).

## ARA recognition problems encountered and fixes

- None at the REAPER end once the plugin was deployed. Build-side, two plan
  assumptions needed correction (recorded in the task ledger):
  - JUCE 8.0.9 does **not** bundle the ARA SDK and has no `juce_ara` module;
    ARA support is enabled via `juce_add_plugin(... IS_ARA_EFFECT TRUE)` plus
    `juce_set_ara_sdk_path(...)`, with ARA SDK 2.2.0 (Apache-2.0) fetched via
    CMake FetchContent from `Celemony/ARA_SDK` (`releases/2.2.0`, per JUCE
    8.0.9's `docs/ARA.md`).
  - The archive ID is set through the CMake target property
    `JUCE_ARA_DOCUMENT_ARCHIVE_ID` (from which JUCE generates
    `JucePluginARADocumentArchiveID`); the plugin binary contains
    `com.berlinkeymaps.singtocc.v1` and REAPER accepted it.

## Spike caveats (throwaway — replaced by Task 7)

- The one-shot `spikeReadRegionSamples` call happens on the audio thread in
  `processBlock` (guarded by an atomic once-flag). This is acceptable for the
  spike but must NOT carry forward: Task 7's real analysis runs off-thread via
  the document controller with proper `beginEditing`/`endEditing` discipline.
- The `ARARegionID → region info` map the plan named is keyed by
  `ARAPlaybackRegion*` instead — the ARA SDK has no region IDs.
- The region info recorded here (sample count/rate/channels only) is spike
  state; Task 7 replaces it with `RegionAnalysis` (envelope, curve, CC events)
  in the document-held `AnalysisCache`.
