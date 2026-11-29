# SingToCC — Design Document

Date: 2026-11-29
Status: Awaiting approval

## Intent and why

Programming dynamics for sustaining orchestral virtual instruments (longs,
legato) by hand is deeply unmusical. Drawing CC curves with a mouse produces
geometric shapes, not phrasing; a modwheel under the non-dominant hand doesn't
track what the musical imagination is doing. Hardware breath controllers solve
this (the player's body produces the dynamics), but they're expensive and
unpleasant to maintain.

**The idea:** the user sings the dynamics they want — not the pitches, just
the shape — alongside their already-programmed MIDI. The plugin analyzes the
sung recording and bakes the energy envelope into a MIDI CC curve (e.g. CC1 or
CC11) that lands as editable events on the track. The voice becomes a free,
always-available breath controller, and the result retains the human
micro-timing of a real performance.

This is a **personal tool**, built for the author's own use in REAPER. If it
proves genuinely useful it may be developed further for others, but it will
**always be free**, so all dependencies must be GPL-compatible (JUCE GPL tier
qualifies).

## Goals

- Turn a recording of the user singing along into a MIDI CC dynamics curve,
  applied to the existing MIDI.
- The curve lands as **editable CC events** in REAPER's MIDI editor — the
  starting point for any hand-tweaking, replacing mouse-drawing from scratch.
- Two delivery routes for the same rendered curve:
  1. **MIDI out** from the plugin, bounced into the item via REAPER's
     "Apply track/take FX to items (MIDI output)".
  2. **Drag-and-drop `.mid` export** from the plugin UI, containing
     **CC events only** (no note events, no duplicates of existing MIDI).
- Single target CC, chosen from a dropdown.
- Per-take **auto-normalization**: the performance maps to the full 1–127
  range (quietest meaningful singing → 1, loudest → 127).
- **Scale control** with low/high values to remap the output range after
  normalization (e.g. "keep this performance between 30 and 110").
- **Gate threshold** defining where "zero" is in the audio: below the gate is
  silence → CC floor. The gate **auto-sets** per take but is user-adjustable.
  Silence between phrases therefore reads as low CC — the "air runs out"
  behavior.
- **Literal envelope for v1**: faithful to the sung energy; smoothing,
  vibrato suppression, and consonant-spike handling are deferred until ears
  demand them.

## Non-goals

- No polyphonic/multi-voice support. The singing is one monophonic
  performance. Routing the CC to multiple tracks is done in the DAW.
- No modification of the user's MIDI notes — timing, negative delays,
  keyswitches, articulations stay exactly as programmed. Only the CC
  performance lane is produced.
- No pitch analysis of the singing — pitch is irrelevant and discarded.
- No live/breath-controller real-time mode (sing-then-bake only).
- No support for DAWs other than REAPER in v1. Nothing is done to *break*
  portability, but no effort is spent on other hosts.

## Anti-goals

- A product-feel install/packaging/signing experience. It's a personal tool.
- Over-processed, "helpful" envelopes that smooth away the user's intentional
  gestures. v1 stays literal even if the raw curve is imperfect — hand-fixing
  an honest curve is the workflow; fighting a mangled one is worse than mouse
  drawing.
- Any dependency that can't ship free/GPL.

## Constraints

- **Platform:** VST3 plugin with ARA2, built with JUCE (GPL tier). REAPER
  supports ARA2 **only via VST3** (not AU), introduced v5.97, actively
  maintained.
- **ARA provides no MIDI path** — it is purely the audio-analysis channel.
  CC delivery goes through the plugin's own MIDI event output (VST3
  "Legacy MIDI CC Out" events, supported by JUCE) and the drag-drop file.
- **REAPER ARA quirks (all with known workarounds, from research):**
  - REAPER instantiates the plugin multiple times (EditorView/EditorRenderer
    + per-region PlaybackRenderers). Host automation of parameters does not
    reliably reach playback instances → analysis state must live in the ARA
    document, not in plugin parameters.
  - The JUCE project must set a "Plugin ARA Document Archive ID" or REAPER
    will not recognize the VST3 as ARA.
  - ARA plugins are forced to the front of the FX chain.
  - Playhead retrieval per instance is fiddly in REAPER's multi-instance
    hosting.

## Workflow (the user experience this must deliver)

1. User programs MIDI as usual (notes, timings, keyswitches — done).
2. User records themself singing the dynamics along with playback on an
   audio track. Pitch irrelevant; only energy matters. Timing is
   as-performed, which is the point.
3. Plugin (ARA, analysis-only) on that track reads the audio region.
4. User picks the target CC from a dropdown; gate auto-sets (adjustable);
   curve auto-normalizes to 1–127; scale low/high handles available.
5. User bakes: either drag the `.mid` (CC-only) onto their MIDI item, or
   bounces the plugin's MIDI output into the item.
6. User hand-tweaks the resulting CC events in REAPER's MIDI editor like any
   other CC.

## Decisions made by the human partner

- Sing-then-bake, not live.
- Monophonic target instruments; DAW handles multi-track routing.
- Fixed single CC via dropdown (not simultaneous multi-CC bake).
- Auto-normalize to full 1–127, then scale low/high handles.
- Silence below the gate = CC floor ("air runs out"), not hold-last-value.
- Gate threshold: auto-set per take, user-adjustable.
- Literal envelope for v1; no smart processing yet.
- Personal, free, GPL-compatible stack (JUCE).
- REAPER first and only for v1.
- `.mid` export contains CC events only.
- **All control-panel settings are persistent** (live ruling, 2026-11-29):
  target CC, gate, scale low/high and the bar selection are archived with
  the project through the ARA document archive, so they survive REAPER
  restarts and project reloads. The **default target CC is 1** (modwheel;
  changed from 11 the same day).
- Normalization/gate scope is **per audio piece**: if the sung audio is split
  into separate items, each item re-normalizes to its own full 1–127 range.
  The curve's range may therefore depend on how the audio is sliced — that is
  accepted and intended.
- Curve re-render is via an explicit **bake/apply button**, not live updating
  while controls are dragged. Workflow is: sing, look, adjust gate/scale,
  bake.

## Known open risk (verify by spike before committing)

**The exact cross-track bake step.** The plugin lives on the *audio* track
(the singing); the MIDI item lives elsewhere. The mechanism is proven
(ReaGate precedent, official REAPER feature), but which final workflow feels
right — MIDI send to the instrument track, a small companion ReaScript that
merges the curve into the existing take via `MIDI_InsertCC`, or just the
drag-drop `.mid` — should be established by using it, before one is crowned
"the" workflow and documented. A throwaway spike (JUCE ARA skeleton reading
samples + emitting test CC) answers this cheaply. The spike also verifies how
REAPER aligns a dropped `.mid` relative to item start vs. timeline position,
and whether the bounced MIDI-out take lands on the audio track needing a move
that preserves position.

## Calls made by the builder (check these while reading)

- **Tempo alignment:** the export does **not** assume constant tempo in the
  sense of ignoring the project's tempo — the `.mid` embeds the project's
  BPM so the curve stays musically aligned regardless of item placement.
  **Event positioning (revised by the human partner, 2026-11-29, after live
  use):** the file is anchored at the first selected bar — tick 0 = that
  bar, events are written relative to it — so a dropped item spans just the
  exported bars and the user places it by where they drop (matching how
  other plugins' drag exports behave). The earlier timeline-absolute
  timestamps made every drop land as a "bar 1 out to the last event" item
  with empty padding in front.
- **Re-recorded audio:** the plugin re-analyzes on ARA content-update
  notifications (region/source changed), with an explicit re-scan control as
  a fallback, so re-singing never leaves a stale curve.

## Left to the builder

- Envelope extraction specifics: RMS window vs. attack/release ballistics
  (standard envelope-follower territory — Melodyne, Blue Cat DP Meter Pro,
  Gig Performer all use these).
- CC event density on output (breath controllers conventionally emit around
  30–50 Hz; pick something that bakes smooth but stays editable).
- Gate auto-calibration method (noise-floor estimation from the take).
- How normalization finds "quietest meaningful singing" robustly.
- Plugin UI layout (dropdown, scale low/high, gate threshold, drag hotspot,
  curve preview).
- ARA plugin role configuration for an analysis-only plugin in JUCE
  (no audio modification needed).
- Repo/build scaffolding (JUCE via CMake, GPL tier, ARA plugin variant).

## Prior art (from research)

- Nearest match: Melodyne studio's old "MIDI Out Envelope" (amplitude →
  CC11 or any CC) — same idea, buried in a note-editing workflow.
- Live equivalents: Blue Cat DP Meter Pro, Gig Performer Envelope Follower
  (real-time audio → CC, not offline bake).
- ARA-to-MIDI is proven (Melodyne, INSEKTIQ TONIQ, Synthesizer V) but all
  deliver **note events**; no known ARA plugin emits continuous CC curves.
  This combination — offline vocal take → CC dynamics curve — appears to be
  novel.
