# DAW compatibility rules

Elementary is always Cubase (and any VST3/AU host) compatible: it loads, plays, automates and
saves like any plugin. Every change is checked against this list before it is merged.

## 0. Until v2.0: no backward compatibility (Saar, 2026-12-14)

"Never make an effort for backwards compatibility in these stages." Until v2.0:

- Parameter IDs, ranges, defaults and menu lists may change freely. No "Classic" parameters
  that keep an older behaviour, no migrations (`StateSerializer` loads a state as it is).
- A project or preset saved by an earlier version may load differently (a removed parameter's
  automation lane stops acting; a menu whose list changed shows another item).
- Section 1 (identity) still binds: changing it would make Cubase lose the plugin.
- The rules marked **frozen** below bind again from v2.0. The per-version notes under them are
  the history of how each was handled before this decision.
- v1.5.2 removed every compatibility layer: the Classic unison and `oscN.unison`, Send
  (`fx.space.mix`; delay and reverb Mix are always dry/wet), the Classic trance gate
  (`gate.mode`, `gate.attack`, `gate.release`), `lfoN.syncRate` and `fx.delay.syncTime` (the LFO
  Rate and Delay Time menus hold the full lists: 16 bars to 1/32, 1/32 to 1/1), the retired
  `lfoN.depth` and `lfoN.target`, and schemas 1 to 4 with their migrations (schema 5). EQ Mode
  (Tone, Isolator) and Chorus Mode (Chorus, Ensemble) stay: both items of each are sounds, not
  compatibility. Defaults are now the new-sound values (Isolator EQ, 1 unison voice).

## 1. Identity (frozen)

The stable plugin's manufacturer code (`Saar`), plugin code (`Elm1`), bundle id
(`com.saarubio.elementary`) and product name (`Elementary`) never change. Cubase
stores them in every project; changing any of them makes saved tracks lose the
plugin. The dev flavour (`ElmD`, `Elementary Dev`) can never replace the stable one.

## 2. Parameters (frozen from v2.0)

- All IDs live in `source/core/ParameterIds.h`.
- Never rename or remove an ID. Never change its range, skew or default.
- New parameters are only appended, with the `introducedIn_x_y` version hint of
  the release that adds them.
- A parameter the plugin moves on its own (for example a Shape knob driven by a
  Factor) is **display-only**: the derived value is never sent back to the host.
  Only the user's own gestures and the host's automation change parameters.
- Every Factor-driven parameter has an automatable Link switch (`<id>.linked`).
  The switch alone decides who owns the sound, checked every block: linked = the
  Factors, unlinked = the parameter's own value. An automation lane on a linked
  knob is ignored and the knob says "automated, but linked".
- Taking a linked knob over (a drag, or a tap on its link) is one user gesture:
  it copies the Factor value into the parameter, then switches the link off, so
  the sound never jumps.
- Every UI control sends begin/end gestures (attachments, or `ParameterBinding`
  in `ui/Controls.h`), so Touch and Latch automation work.

## 3. State

- State is saved by `getStateInformation` as XML wrapped with a schema number
  and the plugin version (`source/core/StateSerializer.*`).
- From v2.0: bump `currentSchemaVersion` whenever the saved layout changes, and add a
  migration step. Migration steps are never edited once released. Before v2.0 there are none.
- A project saved by a newer Elementary still loads in an older one: unknown
  parts are ignored.
- The window size (v1.0) is saved as the `ui.scale` property of the parameter
  tree (0.7 to 1.6 of 1260 x 900, aspect fixed), like the chosen view. Not a
  parameter; changing it does not mark the project as changed.
- User presets (v1.0.1) are files in the same wrapped format as the state, read through the
  same migrations; the parameter tree minus the `ui.*` and `preset.*` properties and the
  standalone tempo. A parameter a preset lacks loads at its default. Loading sets each
  parameter as one begin/set/end gesture, so the host sees a user change. The loaded preset's
  path is the `preset.file` property (not a parameter).
- Edited SEQ patterns (v0.12, schema 3) are saved as a "SeqEdits" child of the
  parameter tree, in the patterns' notation; only edited ones are written. They
  are not parameters (not automatable). An edit calls updateHostDisplay with a
  non-parameter state change, so the host marks the project as changed.

- **Modulation (v1.1, schema 4).** Modulator slots (`modN.type`: off, LFO, envelope) and eight
  routes (`routeN.source`, `routeN.target`, `routeN.depth`). Source and target are integer
  parameters with spare range (0-31, 0-255), and the destination list in
  `core/ModRouting.h` is append-only, so adding sources or destinations never changes what a
  project plays or how its automation reads. Old projects: each LFO's target and depth
  (`lfoN.target`, `lfoN.depth`) become routes on load (migration step 3); those two parameters
  stay in the list, renamed "(unused)", and do nothing. One-time exception to the frozen rule,
  made before v1.0.0 was signed off: automation lanes on them stop acting. Measured: a
  v1.0.1 project renders within 0.000002 of v1.0.1 (the depth's round trip through its new
  range), below the 0.00015 the engine already differs between block sizes.
- `routeN.smooth` (rc.2): ms, 0 = off. Smoothing runs per sample on the five original targets
  and once per grid cell on knobs, so it is the same in real time and in an export.
- `lfoN.unipolar` default became on in v1.1 (depth starts from the knob). Migration step 3
  writes every old project's polarity explicitly (off when it was never saved), so nothing
  older changes; only new sounds start unipolar.

- **Elements (v1.2).** Three Link switches appended for Acid (`filter.accent.linked`,
  `fx.drive.amount.linked`, `fx.delay.mix.linked`, introducedIn_1_2). A Link switch only hands a
  knob to the Factors when the current element's Factors drive it (`driversOf`), so Bassline
  projects, whose Factors never drove these, play exactly as before. The element tabs keep each
  element's sound in an `ElementMemory` child of the parameter tree (with its preset link);
  presets never carry it. SEQ edits are kept per element: Bassline keeps its v0.12 keys
  (`g0s1`), other elements add their number (`e1g0s1`); older versions ignore the new keys.
  No schema bump: nothing older needs migrating.
- **Acid's Evolve** drifts cutoff and filter decay on the knob-route grid (song position), so
  exports match playback. Measured: Acid's resonant Diode line differs 0.0027 between blocks
  of 512 and 333 with or without Evolve (Bassline: 0.00014); in the known issues. Since
  v1.2.0-rc.2 (more resonance, more drive) that is 0.005 with Evolve off and 0.0047 with it on:
  Evolve still adds nothing of its own.
- **v1.2.0-rc.2.** `fx.drive.boost` (0..1, default 0) and its `fx.drive.boost.linked` switch
  appended (introducedIn_1_2). At 0 the drive runs its old path untouched, so Bassline and
  every older project are unchanged (measured within 0.000002 of v1.0.1). Acid-only rules,
  none of which reach Bassline: a knob route on Cutoff sweeps up to 6 kHz rather than 20 kHz
  (the share-of-travel rule, with a lower ceiling); accented pattern steps play at velocity
  127 and plain steps at 96 regardless of the played key; an accent also shortens the filter
  decay, scaled by the Accent knob.
- **v1.2.0-rc.3.** `fx.eq.mode` appended (Classic, Isolator; default Classic, introducedIn_1_2):
  every saved project keeps the EQ it had; only new sounds (Init, an element's first visit)
  start on Isolator. Acid-only rules, none reaching Bassline (measured within 0.000002 of
  v1.0.1): pattern steps play at velocity 127 (accent) or 64; the drive runs with auto level;
  part of the accent's gain is applied after the drive; only legato notes glide; Env Amount
  sweeps the whole Cutoff travel (routes still stop at 6 kHz). Acid's block-size difference is
  0.0028 again (512 vs 333).
- **v1.2.0-rc.4.** Appended (introducedIn_1_2): `fx.dist.type` (Overdrive, Hard clip, Fuzz,
  Tube amp, Rectify, Bitcrush; the list is frozen from here, a choice never grows),
  `fx.dist.drive`, `fx.dist.tone`, `fx.dist.mix` (default 0 = true bypass, so every older project
  plays as before), and the Link switches `fx.dist.drive.linked`, `fx.dist.mix.linked`. Acid's
  Dirt no longer drives `fx.drive.boost` (its link switch stays, unused there). The Distortion's
  8x oversampling adds a few samples of group delay inside the unit while Mix is above 0; the
  clean path takes the same delay, and nothing is reported to the host (under 0.1 ms).
- **v1.3 (Smooth unison).** Appended `osc1.voices` and `osc2.voices` (0..10, introducedIn_1_3).
  0 = Classic: the v0.3 unison set by `oscN.unison` and the v0.6 Supersaw, exactly as before.
  Every project and preset saved before v1.3 loads with 0, so it sounds the same and automation
  on `oscN.unison` keeps working. 1..10 = the Smooth unison. Only new sounds (Init, an element's
  first visit) start at 1. The Synth page's Unison knob moves `oscN.voices`.
- **v1.3.1.** No new parameters. Window state only: `ui.synthOpen` and `ui.scroll` join
  `ui.view` in the saved state (never in presets); `ui.view = "synth"` from older projects opens
  the page with the Synth section open. The header's Gain is `master.gain`.
- **v1.3.2.** Appended `fx.space.mix` (Send, Blend; default Send, introducedIn_1_3_2 = 104):
  every older project keeps the send behaviour of `fx.delay.mix` / `fx.reverb.mix`; only new
  sounds start on Blend (dry/wet crossfade, delay into reverb). The Mix ranges are unchanged.
- **v1.4 (Lead).** Appended (introducedIn_1_4 = 105): `voice.vibrato.depth` (cents, default 0 =
  off), `voice.vibrato.rate`, `voice.vibrato.delay`, and Link switches for the knobs Lead's
  Factors drive (`osc1.voices`, `osc1.detune`, `osc1.width`, `osc2.level`, `fx.delay.feedback`,
  `fx.reverb.mix`, `fx.reverb.size`, `voice.vibrato.depth`, `voice.vibrato.delay`). Bassline's
  and Acid's Factors never drive them, so older projects play as before. Poly glide applies to the
  Lead element only. The Factors' loudness trim now applies only when at least one link the
  element's Factors drive is on (it counted every switch since v1.2).
- **v1.4.1.** Appended `mod1.bypass` .. `mod4.bypass` (default off, introducedIn_1_4_1 = 106). A
  bypassed modulator's routes play nothing (as if its depth were 0); the routes themselves stay
  set.
- **v1.5 (Pad).** Appended `fx.chorus.mode` (Classic, Ensemble; default Classic), `fx.vowel.position`
  (default 0.5), `fx.vowel.mix` (default 0 = off), `fx.reverb.shimmer` (default 0 = off),
  `fx.lowCut` (Hz, default 0 = off) and the Link switches of `noise.level`, `fx.chorus.mix`,
  `fx.vowel.position`, `fx.vowel.mix` and `fx.reverb.shimmer` (introducedIn_1_5 = 107). Only Pad's
  Factors drive these; every default is a true bypass. Pad-only behaviour, gated on the element:
  a SEQ step plays the whole held chord ("~" ties to the next step), and a re-struck note reuses
  its ringing voice.
- **v1.5.0-rc.2.** Appended `pad.sweep.length` (1, 2, 4, 8 bars; default 4), `gate.mode` (Classic,
  ADSR; default Classic, so older projects keep the v0.4 gate; new sounds start on ADSR),
  `gate.env.attack/decay/sustain/release` and `gate.tie.1` to `gate.tie.64` (default off). Pad's
  Movement became a looping sweep and the Vowel now leaves the lows untouched (Pad-only units,
  unreleased before this rc).
- **v1.5.1.** Appended `lfo1.syncRate` .. `lfo4.syncRate` (Classic, then 16 bars .. 1/32) and
  `fx.delay.syncTime` (Classic, then 1/32 .. 1/1), introducedIn_1_5_1 = 108. The pattern for a
  menu that needs more items: a new menu whose item 0 "Classic" defers to the old one, so older
  projects and their automation are untouched; the UI shows the full list and writes the new menu.
- **Keyboard in a host (rc.4).** In a plugin build no component takes keyboard focus (only the
  preset name box while it is open), so the host keeps its shortcuts. The standalone app keeps
  the computer keyboard for notes.

## 4. Audio thread

- No memory allocation, locks, file or network access, or logging in
  `processBlock`.
- Works at every sample rate (44.1 to 192 kHz) and every block size, including
  0 and odd sizes. Nothing assumes the block size from `prepareToPlay`.
- `reset()` silences everything: hosts call it on transport jumps and before
  offline renders.
- Parameter changes are smoothed so automation never clicks.
- Output only. Zero latency. The tail length is reported.
- **Outputs (frozen, v1.0).** Output 1 "Output", mono or stereo, on: everything
  plays here. Output 2 "Kick", stereo, off by default. Cubase stores a plugin's
  outputs in the project, so the Kick output is declared from v1.0 although it
  stays silent until the Kick element; activating it in Cubase now gives a
  silent pair. Never add, remove or reorder outputs after this.
  (The oscillators run at twice the rate, v0.9; the half-band filter that brings
  them back adds 0.2 ms between a note-on and its sound, too little to report or
  compensate, and the same in real time and offline.)

## 5. Tempo and transport

- Tempo and position come from the host playhead when it is playing; the
  standalone app uses its own BPM (the Internal Tempo parameter, which is
  ignored whenever the host reports a tempo).
- Patterns use the host's grid while it plays. A loop, locate, start or stop
  ends every pattern note first, so no note is ever left hanging. Stopping the
  host also ends a latched pattern (v0.12); keys still held keep playing.
- The plugin never takes the space bar: keys it does not use go back to the host.
  Only the standalone app uses space (to stop a latched pattern).
- Routes on knobs (v1.1) move them once per 256 samples on a fixed grid in song time, not
  per host block, and each grid cell uses the modulator's value at its start, so real time
  and offline exports match (measured at blocks of 64, 333, 512, 4096: the same 0.00014 as
  without routes). The five original targets (Cutoff, Pitch, Osc mix, Width, Volume) still
  move every sample.
- Anything rhythmic (arp, sequencer, gate, LFOs) locks to the host's beat
  position, so bouncing and real-time playback sound identical. A retriggered
  LFO (v0.9) restarts at each note start instead, which is just as repeatable.

## 6. Manual check before each version is tagged

1. Load in Cubase, play, save, close, reopen: the sound is identical.
2. Automate a knob in Write, play back in Read: it follows.
3. Change sample rate and buffer size while loaded: no crash, no glitch.
4. Export audio (offline render): matches real-time playback.
5. Two instances side by side: independent.
6. Play a SEQ pattern while Cubase loops: notes stay on the grid, nothing hangs
   at the loop point, stop or locate.
7. Automate a Factor: the linked knobs follow. Automate a linked Shape knob: it
   is ignored until its link is switched off (also automatable).
8. Resize the window from its corner, save, reopen: it opens at that size.
9. Activate output 2 (Kick) in the VST Instruments rack: the project still plays
   on output 1 and output 2 is silent.
10. Save a preset, change a knob (the name gets `*`), load another preset and come back:
    the sound is the saved one. Save the project, reopen: the preset name (and `*`) is right.
11. Open a project saved before v1.1 that uses the LFOs: it sounds the same, and the LFO
    targets show as tags. Add an envelope and a knob target, export offline: matches playback.
