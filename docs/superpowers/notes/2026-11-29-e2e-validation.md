# End-to-End Validation — 2026-11-29

Live validation of the spec's "Workflow" section, exactly as written, in REAPER
7.84 (portable, `F:\OneDrive\ReaperPortableInstall`). Plugin build deployed at
12:05 to `C:\Program Files\Common Files\VST3\SingToCC.vst3`.

Workflow exercised: a short 4-note sustain phrase (string long patch, CC
dynamics) on a MIDI track; the author sang the dynamics along on an audio
track; SingToCC inserted on that track; target CC picked; **Bake**.

## Checklist results — all PASS, no defects found

| Check | Result |
|---|---|
| Editor smoke check (Task 9): opens cleanly, all controls visible | **Pass** |
| Bake: preview shows the sung shape; auto gate value plausible | **Pass** |
| **Bounce route**: right-click audio item → "Apply track/take FX to items (MIDI output)" → CC-only MIDI take, musically aligned with the phrase | **Pass — aligned** (no position offset observed) |
| **Drag route**: drag the editor's "Drag me → .mid" onto the existing MIDI item → CC-only take, aligned | **Pass — aligned** |
| Silence between sung phrases reads as low CC (gate behavior, spec decision "air runs out") | **Pass** |
| Re-sing and re-bake: replacing the audio take then baking produced the fresh curve, no stale state | **Pass** |
| Split the audio item and bake: each piece re-normalized to its own full 1..127 range | **Pass** |
| Gate/scale tweak + bake: range changed as expected; no live update before the button; the instrument swelled with the sung shape | **Pass** |

## Notes

- **Review Focus 5 (density vs `.mid` timing / alignment)**: no measurable
  position offset on either delivery route. The 120 BPM / PPQ 960 export and
  the playhead-synced emission both land the curve on the phrase; the baked
  MIDI take needed the usual move from the audio track to the MIDI track
  (position preserved), as the spec's open-risk section anticipated. Both
  routes are usable; which one becomes "the" workflow stays a user choice,
  consistent with the spec's intent to decide this by using it.
- The bounce-produced take contains CC events only — no note events, no
  duplicates of the programmed MIDI (spec decision verified live).
- Manual checklist results were provided live by the author at the machine;
  nothing was self-marked.

The spec's open risk (cross-track bake mechanics) is closed: analysis side
verified in the ARA spike (see `2026-11-29-ara-spike-findings.md`), delivery
side verified above.
