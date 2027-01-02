# Changelog

All notable changes, newest first. Versions follow SemVer.

## v1.8.0-rc.17 (back to the last jam)

- **Play / pause on the JAM button.** Pause silences the jam and keeps it; play brings it back from
  its first bar, every element on the keys it was playing. After Jam off it does the same in one
  click: Jam on, and the last jam plays. The word JAM works as before (on starts silent).
- The last jam is kept with the project, and a jam saved while paused keeps what it played.
- In the app, the space bar pauses and plays the jam while Jam is on.

## v1.8.0-rc.16 (oscillator levels, smoother sound, jams that remember)

rc.14 and rc.15 were not released; everything in them is here. From Saar's testing and an outside review (PRs #1, #2).

**Mixing the oscillators and the Sub**

- **Every wave is equally loud at the same Level.** A square was 4.8 dB louder than a saw, a sine
  1.8 dB, so a second oscillator buried the first. Now a saw and a square at 100% are equals.
- **Level is a fader**: 50% is 12 dB down (it was 6), so blending uses the whole knob.
- The built-in sounds are rewritten for it and sound the same.
- **Your saved jams, presets and projects keep their sound**: their Levels are converted as they
  open (a square that read 34% reads 77%). The files aren't changed until you save.

**Fixed**

- **Pad in Cubase answers at once.** A key pressed in the middle of a held bar waited for the next
  bar. It now joins the chord the pattern is holding, also after a locate or a loop.
- **The first note after loading is at full strength** (the first kick lost 18.5 dB).
- Delay and Reverb no longer replay an old tail when their Mix comes back from zero.

**Jams**

- **Save "Jam #1"** writes over the jam you loaded; **Save as...** makes a new one. The current jam
  is ticked in the menu.
- **A jam remembers what was playing**: the keys each element's Arp or sequence was running from.
  Loading it with Cubase stopped plays it again.

**Sound**

- **Lead and Pad**: a stereo Chorus and Ensemble; stereo echoes and plate. Pad's vowel follows
  Movement, a little behind the filter.
- **FLOW** on a random (S&H) LFO glides between its values. Off by default.
- Delay time, Reverb size, unison count, Osc mix, the Sub's filter switch and the Distortion type
  change smoothly on held notes.
- Acid's extreme settings stop softly at full scale and keep their loudness.

**About**, in the preset menu: the version, the build, the format and host, the system, with a Copy
button for a bug report.

Also: `tests/DspTransitions.cpp`, a small optional check (README); the page says to double-click
the signed installer.

## v1.8.0-rc.13 (signing really signs)

- **`make-installer.sh` didn't sign rc.12**: it took the first Developer ID identity before
  looking for the Installer one, found none and fell back to ad hoc. It now looks for each kind,
  prints both before signing, and rc.13 is the first signed and notarized installer.
- **`setup-signing.sh request` makes one request per certificate** (Apple takes a request only
  once), copied to the Desktop; `import` imports each key with its certificate and cleans up.

## v1.8.0-rc.12 (signed and notarized installer)

- **`scripts/setup-signing.sh`** sets up your Apple Developer ID once per Mac, from the command
  line except Apple's two web steps: `request` (a key and a certificate request, in
  ~/.elementary-signing), `import` (the two downloaded certificates, the key and Apple's
  intermediate into the login keychain, then the files are deleted), `notary` (the
  notarization login, stored in the keychain by notarytool), `check`.
- **`make-installer.sh` signs and notarizes** when they are there: the plugin and the app with
  the Developer ID Application certificate and the hardened runtime (the app may use an audio
  input), the package with the Developer ID Installer certificate, then Apple's notary service,
  stapling and a Gatekeeper check. The install note then says: just double-click. Without
  them it builds the ad-hoc package as before.

## v1.8.0-rc.11 (the page offers the newest release)

- **The page's download was one version behind.** GitHub listed rc.10 after rc.9, and the page
  took the first in the list. It now takes the latest published release.
- **`publish-release.sh` publishes the page last**, after the release, so the page never offers
  a version that isn't up yet.
- The JAM button's tooltip describes the tab squares (it still spoke of the old mixer).
- `.wrangler/` is ignored by git.

## v1.8.0-rc.10 (install help; the build's own version shown)

- **Install help** (HOW-TO-INSTALL.txt and the page): on macOS 15 and newer only Open Anyway in
  Privacy & Security works (right-click › Open doesn't), the button shows for about an hour after
  the blocked try; and the Terminal way for any macOS (`xattr -d com.apple.quarantine`, then
  open). Saar used it.
- **The plugin shows its release candidate** under the version in the header (v1.8.0 / rc.10),
  taken from the git tag when the build is configured, so a tester can tell which build runs.

## v1.8.0-rc.9 (the page on Cloudflare Pages)

- GitHub Pages builds stayed queued (no runner), so **`publish-release.sh` can publish the page
  to Cloudflare Pages** with wrangler, pinned to the account named in this clone's git config
  (`elementary.cloudflareAccount`, never committed), project `elementary-synth` by default. It
  creates the project the first time. Without that setting it uses GitHub Pages as before.

## v1.8.0-rc.8 (open source; publishing fixed)

- **Open source** under the GNU AGPL v3 (`LICENSE`), as Saar decided; the page says so.
- **`scripts/publish-release.sh`** pushes main and only this version's tag (old tags can't block
  it), then the page, then builds the installer and makes the release, so the page is up even if
  the build fails. A failed push says to run `gh auth setup-git`. Steps are numbered.

## v1.8.0-rc.7 (a web page with the download)

- **`site/`**: one page in the plugin's look (the cream panel, the Factor colours, JetBrains
  Mono): the download button for the newest release with its version, date and size, a test
  version tag on release candidates, screenshots by element (Bassline, Acid, Kick, Jam, the
  sequencer), the release notes, and the install steps for an unsigned package. It reads the
  releases from GitHub, so publishing a version updates it.
- **`scripts/publish-release.sh`**: for the tagged version on main: builds the installer (or
  `--skip-build`), pushes main and the tags, creates or updates the GitHub release with the
  .pkg and HOW-TO-INSTALL.txt (notes from this CHANGELOG; an -rc is a pre-release), puts `site/`
  on `gh-pages` and turns GitHub Pages on the first time. Stops if the repo is still private.

## v1.8.0-rc.6 (an installer for friends)

- **`scripts/make-installer.sh`** builds `dist/Elementary-<version>-mac.pkg`: the stable
  Elementary as a VST3 and the standalone app, universal (Apple Silicon and Intel), macOS 11 or
  newer, ad-hoc signed (no Apple Developer ID yet). Each part can be unticked in the installer;
  the bundles install exactly where they belong (not relocatable). Builds in `build-installer/`
  and installs nothing on the Mac that builds it.
- **`dist/HOW-TO-INSTALL.txt`** for friends: allowing an unsigned package (Sequoia: Open Anyway
  in Privacy & Security; older: right-click, Open), where things go, how to remove them.
- `ELEMENTARY_COPY_AFTER_BUILD` (CMake option, on by default) so the installer build doesn't
  install into ~/Library.

## v1.8.0-rc.5 (Jam: taller tabs only in Jam; the square is ON)

Saar on rc.4: "This is perfect!", and two changes:

- **The tabs grow only in Jam.** Jam off, the window is back to 900 px high with the short
  tabs; JAM on, the window grows by 64 px and the tabs hold the mixer. The window keeps its
  scale.
- **The square in each tab's corner is its ON in Jam** (yellow = playing in the jam; click it).
  The ON buttons are gone. Out of Jam the square marks the element in front, as before.

## v1.8.0-rc.4 (Jam on one grid; the mixer in the tabs)

Saar on rc.3: "much better", and: an element started later began on the key, off the beat.

- **One grid for the jam.** The first key when nothing plays starts the jam's clock (its bar 1);
  an element started later joins where the loop is, from the next step, in step with the
  others. An element with Latch off (played live) still answers the key at once.
- **The mixer is in the element tabs**, under each name: ON, its octave and its level on a
  vertical fader, with the level in dB. The header row is taller for it (the window grew by 64
  px); the Perform faders are as they were. The jams moved to a JAMS button next to JAM (load,
  or "Save jam...").
- **Unticked, an element falls silent but keeps its keys**: ticked again, it plays on at once,
  on the grid, with no key.
- **A note on an unticked element in front ticks it**, and it plays.
- An element first visited in Jam is latched too (it started unlatched in rc.3).
- Checked: an element started late on Lead (key at step 7.79) starts at step 8.00; unticked it
  is silent, ticked again it plays on with no key; a key on an unticked element ticks it and it
  plays; the rc.3 checks still pass.

## v1.8.0-rc.3 (Jam, simpler: a mode; the Kick's SEQ and Latch)

Saar on rc.2: "super buggy": changing tabs sometimes stopped the jam, the volume and the knobs
were unsteady. Cause: the keys and the latch lived in the main engine, so the element left was
handed to a fresh engine that knew nothing of them; and the mixer panel redrew under the drag.

- **JAM is a mode** (the JAM button). On, with Cubase stopped: every ticked element has its own
  player and engine and keeps them. The tabs only choose which element you see and which the keys
  play: moving between them stops nothing. A key on an element starts its sequence, as always.
- **Everything latches** when JAM goes on (the Kick too). Turn Latch off on one element to play it
  live while the others run.
- **The mixer** is a slim bar under the preset row (it covers nothing): per element ON (untick
  to stop it), its level and its octave; the jams (SAVE JAM, load) at the end.
- **PLAY / STOP** rest in Jam. **JAM off: everything stops** (Saar).
- With Cubase playing, Jam changes nothing: only the element in front plays.
- **The Kick has SEQ and Latch**: Plays from SEQ (its own A, B, C patterns, four on the floor
  first; a step that plays is a hit, "!" full, else softer; the pattern editor, two bars and 1/32
  as for the others), Beat (with Cubase playing every beat, no key; stopped, every beat while a key
  is held or latched), MIDI (a hit per note). Its play strip has SEQ and Latch (no ARP).
- Checked: in Jam the element in front plays exactly as without; moving to another tab and back
  leaves a latched element bit for bit untouched; a key on the new tab starts its own sequence
  with the other still going; unticked it stops; Jam off stops everything; Cubase playing = no
  change; the Kick's SEQ latched (5 hits in 2 s); jams saved and loaded; 200 fuzz runs clean.

## v1.8.0-rc.2 (Jam; each element's octave; two-bar patterns; jams)

- **Jam** (the JAM button by the preset): a panel with a strip per element. Tick JAM and that
  element plays along with the one in front while Cubase is stopped (or in the standalone app),
  each its own kept sound, from the same keys and the same clock, so their patterns run in step.
  When Cubase plays, only the element in front plays: each track records its own part. Each
  strip has its level (the mix) and its octave. A tab that jams shows "JAM" in its corner.
- **Each element keeps its octave** (Saar): the keyboard's octave is the element's own and comes
  back with it; jamming, each element plays the keys at its own octave.
- **Two bars** (pattern editor: 1 BAR | 2 BARS): a pattern can run two bars (32 steps at 1/16, 64
  at 1/32). Going to two bars repeats the first, so it plays as before until you change the
  second; going back keeps the first.
- **Jams**: SAVE JAM in the Jam panel keeps every element's sound, the patterns, the kick and the
  mix ("Jam #1", "Jam #2"...) in ~/Music/Elementary/Presets/Jams; the menu beside it loads one.
- Checked: a jamming element sounds exactly as it does alone (bit for bit, summed); with Cubase
  playing only the element in front plays; the mix's level; an element an octave up; the Kick
  jamming from the held key; saving and loading a jam (ticks, mix, every element's sound, the
  element in front); two bars (repeat, the second bar's own notes, 64 steps at 1/32).
- Cost: each jamming element runs its own engine (only while it jams).

## v1.8.0-rc.1 (the Kick, an element of its own)

Saar, testing in Cubase: one instrument with two outputs fed by one MIDI track is not clean; his
first vision was the kick as an element of its own. One instrument per track.

- **The Kick element** (the fifth tab, in its red): an instance on Kick plays only the kick, on
  its own track. Its page is the Kick section alone: the factory kicks and yours, Tune, the three
  rows (pitch, amp and tone, click and out) and the beat drawn live.
  - **Plays from: Beat**: a kick on every beat while Cubase plays; stopped (or in the standalone
    app), from the moment a key goes down, on every beat while one is held.
  - **Plays from: MIDI**: a kick for every note you play or draw (any key, any channel), its
    velocity the hit's level.
  - The keys play nothing else on the Kick. Kick presets hold the kick; presets of the other
    elements never do (the rc.6 question when saving is gone).
- **One output.** Output 2 ("Kick") is gone (Saar: cancel the two outputs). Elementary has one
  output, as an instrument per track should.
- **Bassline and Acid** have no kick of their own any more. The **Kick duck** row (red, at the
  top of their page) dips the bass's lows on every beat (Cubase's while it plays, or the
  pattern's), shaped like a kick **Length** ms long, with Duck, Split and Gap as before: the bass
  makes room for a kick on another track without a sidechain. It also works with notes drawn in
  Cubase and the pattern off. KEY and MATCH are gone (they come back in the binding plugin).
- The play strip's KICK switch is gone; on the Kick element the play strip is dimmed.
- The preset display shows what plays the kick and how long it is.
- Checked (private harness): on every beat while Cubase plays; held keys when stopped; MIDI notes
  with their velocity; keys silent otherwise; the bass's dip on Cubase's beats with a drawn note
  (-20 dB under 100 Hz right after the beat at Duck 100); no non-finite output in 200 fuzz runs.

## v1.7.0-rc.13 (a saw on the sub)

- **Sub wave: Saw** (Saar), after Sine, Square and Triangle. Locked to Osc 1 like the others,
  starting at its zero crossing so notes do not click; through the filter or not with the Sub's
  FILTER switch. Checked: its 2nd harmonic sits 16 dB under the fundamental through Bassline's
  default filter, where the Sine's is at -51 dB.

## v1.7.0-rc.12 (space in Cubase with the pattern editor open)

- Saar: with the editor open, space stopped Cubase but would not start it again. The editor kept
  the keyboard: the first space reached Cubase through it, the next did not. Now any key the
  editor does not use (space, Cubase's shortcuts) gives the keyboard straight back to Cubase.
  The arrows, Backspace and Delete work from the moment the editor opens and again after a click
  in it.

## v1.7.0-rc.11 (PLAY / STOP, MATCH, your own kicks)

- **PLAY / STOP** (play strip, beside SEQ A B C; Saar: "a play after a stop continues what was
  played before in the same element"): Stop ends the pattern and the keys it plays from; Play
  starts it again from the keys it last played from. Each element remembers its own (Bassline's
  key is not Acid's). With Cubase playing it locks to Cubase's grid as always.
- **MATCH** (Kick section, Bass row): the kick on the bass's note (as KEY), Duck 80, Split
  160 Hz, and a Gap that holds the bass's lows down to the second bass 16th (none when the kick
  already lasts that long). Checked: a 100 ms kick at 145 BPM gets a 107 ms Gap.
- **Your own kicks**: Save kick... in the kick menu keeps the kick's fourteen sound values (Tune
  and Level stay yours, as with the factory kicks) in ~/Music/Elementary/Kicks, one .elmkick file
  each; they are listed under "Your kicks" in every project. Delete "name" (asks first) appears
  when one of yours is showing.
- The play strip's SEQ bay is a little wider for the button.

## v1.7.0-rc.10 (KEYS heard; arrows, Backspace, Delete)

- **KEYS are heard** (Saar: "it draws well, there is no sound"): a key you play while the editor
  listens sounds as you hold it, straight into the engine, around the pattern, so it does not
  move the pattern's root. Checked: heard, stops on release, the pattern never sees it.
- **Arrows, Backspace, Delete** in the pattern editor (Saar): left and right move the blue cursor
  (round the ends); Backspace erases the note before it and steps back, as in text, so it undoes
  the last key; Delete erases the note on it. A held step erases its whole note.
- In Cubase the open editor takes these keys; any other key (space) it passes on to Cubase.
  Closing the editor gives the keys back as before.

## v1.7.0-rc.9 (the sequencer: drag a note's length, KEYS)

- **Note length by dragging** (Saar: "control the length of the note by resizing"): drag a
  note's right edge (a small grip; the cursor turns to resize) to make it longer or shorter, one
  step at a time: a 16th at 1/16, a 32nd at 1/32. Pulled over another note, it replaces it. The
  TIE lane is gone (lengths are still stored as ties, so rc.8 patterns load as they were).
  Erasing a note takes its length with it; a new note is one step long.
- **KEYS** (in the editor's header, on by default; Saar: listen to the keys, and continue): play
  a key and its note is written on the step under the mouse (or the one you clicked, outlined in
  blue); the next key goes on the next step, round to step 1 after the last. The note is the key
  against the root the pattern plays from (folded into the editor's two octaves); accent and
  slide on that step stay. While KEYS is on and the editor is open, the keys (MIDI or on screen)
  do not play the synth; switch it off, or close the editor, to play again.
- Checked: dragging (find the edge, lengthen, replace, shorten), KEYS (write, continue, wrap,
  fold), the processor taking the keys while listening and not otherwise; factory patterns still
  bit for bit as rc.7.

## v1.7.0-rc.8 (the sequencer: ties and 1/32 steps)

- **Ties** (a TIE lane under ACC and SLIDE in the pattern editor): a tied step's note holds on
  through the next step with no new attack; tie that one too and it holds on further, to a rest or
  a step that plays its own note. Drawn as one long block. The Length knob shortens only the last
  step of a tied note; a slide happens from its end. On the Pad, a tie holds the chord the same way
  (its "~" still holds to the next chord as before).
- **1/16 or 1/32** in the editor's header: 16 steps of a 16th, or 32 steps of a 32nd (still one
  bar). Switching to 1/32 keeps every note's start and length (tied over the second 32nd);
  switching back keeps the notes on 16ths and drops those between. Swing moves the 32nds with
  their 16th. The play strip's display shows 32 bars for a 32-step pattern.
- Saved in the patterns' notation: "_" for a tie, "32:" in front of a 32-step pattern.
- Checked: every factory pattern (SEQ A/B/C and ARP, all elements, swing, block sizes) plays
  bit for bit as rc.7; ties, 1/32 timing, swing, conversions both ways and the notation (private
  harness, ALL OK).

## v1.7.0-rc.7 (the tighter bass: FX split, Roll, Decay in 16ths)

- **FX split** (Effects, beside Vowel; Saar: "a split-effects knob with frequencies"): below it the
  bass goes around the drive, distortion, vowel, chorus, delay and reverb, clean, and joins again
  before the EQ (a Linkwitz-Riley crossover: the bands add back up flat). What the effects add is
  high-passed at the split again: a distortion regenerates lows from the top's harmonics.
  Measured with full distortion and delay: the lows change by -27 to -31 dB of themselves (without
  the split: -0.3 to -3.5 dB, i.e. all of them), the top keeps its effects. On by default at
  150 Hz for Bassline and Acid; Off (bottom of the knob) sends everything through, as before.
- **Roll** (a switch beside KICK): the three 16ths after each beat rise, 95 / 108 / 120 (the
  research's rolling accent), the loudest as it was: measured -2.0 / -0.9 / 0.0 dB. Applied after
  the effects (before them the drive squashed it back).
- **Decay in 16ths** ("16THS" on the Amp envelope): the amp and filter decays as set are right at
  145 BPM and follow the tempo (x1.25 at 116 BPM, measured); the Decay knobs read in 16ths
  (1.02 16th = 106 ms at 145). On by default for Bassline and Acid.
- Lead and Pad start with the FX split Off and Decay in ms.

## v1.7.0-rc.6 (presets with or without the kick)

- **Saving asks** (Bassline and Acid): "Save the kick with this preset?", in a modal over the
  window, WITH KICK / WITHOUT KICK / CANCEL. The suggested answer is what the preset already does
  (or, for a new one, with the kick when it is on). Lead and Pad presets never hold the kick.
- **Loading**: a preset with the kick sets it (on or off, every kick knob). One without it (the
  factory sounds, anything saved before, one saved without) leaves your kick as it is, and turning
  the kick does not mark it changed.
- **Init and switching elements** leave the kick as it is.
- Checked (private harness): saved with and without, loaded both ways, the changed mark, Init,
  element switches, a Lead preset.

## v1.7.0-rc.5 (Kick Level down to Off; Align measured, not built)

- **Level** is the kick's main gain and now goes down to Off (Saar: "when I take the level all
  the way down I can still hear the kick"; the bottom was -24 dB). Range Off (-60) to +6 dB,
  -12 dB at the knob's centre. It stands out on a card of its own, in the same place.
- **Align, measured first.** The kick (Rolling) with the Bassline and Acid starting each note at
  every phase from 0 to 330 degrees, and the bass and kick lows summed against apart, over the
  stretch where the first bass note meets the kick's tail:
  - Duck 0: the start phase moves the sum by 0.9 dB at most (Bassline), 0.6 dB (Acid);
  - Duck 80 (the default): 0.1 dB and 0.2 dB.
  The bass plays an octave above the kick's tail and the Duck already takes its lows out where
  the two meet, so there is next to nothing to align. Align is not built.

## v1.7.0-rc.4 (the pair: the bass makes room for the kick)

- **Duck**: under each kick the bass's lows dip, on the kick's own shape: down at the kick's
  start, held while it holds, back as it fades. Only below the **Split** (160 Hz by default, the
  research's crossover): the bass's top (squelch, pluck, acid) plays on untouched. No look-ahead
  and no host sidechain: the synth knows each kick's exact sample, so the dip starts with it.
  Duck 80% by default; 0 leaves the bass exactly as it was.
- **Gap**: how much later than the kick's end the bass's lows are fully back (0-200 ms).
- **KEY**: tunes the kick to the note the pattern plays from (the key you hold), in the kick's
  octave (E1-D#2). Its light shows when the two already agree.
- The Kick section's fourth row, Bass: KEY, Duck, Split, Gap. The picture draws the bass's lows
  (blue) under the kick's pitch and amp.
- Measured (bass alone on output 1, kick on output 2): with Duck 80, the bass under 100 Hz while
  the kick holds -11.7 dB (Bassline), -11.6 dB (Acid); above 2 kHz within 0.2 dB; after the kick
  and the Gap the lows back within 0.02 dB; Gap 120 keeps them down (-15.8 dB) where Gap 0 has
  them back; any host block size gives the same output.
- A first try took the lows out by subtraction (bass minus a low-passed copy): the low-pass's
  own phase left most of them in (-2.5 dB for a -14 dB dip). The split is a Linkwitz-Riley
  crossover now (24 dB per octave, the bands add back up flat).
- Align (the bass's start in phase with the kick's tail) moves to rc.5: it needs its own
  measurement first.

## v1.7.0-rc.3 (the Kick, rebuilt from Saar's kicks)

Saar: rc.2 "still far from the kicks I use today"; the kick sounded like the 909 series. He sent
23 production kicks (his own k1, k2 and lazer, and a 20-kick psy pack) and Kick 3's starting
point (screenshots of its pitch and amp envelopes).

- **Measured.** Every kick analysed (pitch over time, level in 14 bands every 2 ms, harmonics,
  click). Then each was fitted by analysis by synthesis: a model kick adjusted itself until it
  matched, first in the bands, then in its harmonics and its top end (Saar heard the first fits
  as "a bit dirty": they were; the second fits are as clean as the originals). What a modern psy
  kick is, against the rc.2 kick:
  - its pitch starts about 60 semitones up and lands on the note only after 70-100 ms (rc.2:
    by about 40 ms);
  - it holds at full level, then fades: -6 dB at about 80-150 ms (rc.2: 11-18 ms, a 909's
    decay from the start);
  - it is clean: no clipping, a breath of 2nd harmonic, a slightly lifted sub;
  - its click is quiet, 22-35 dB under the body, below 6 kHz.
  Kick 3's start agrees: a pitch line from the top down to the note over nearly an 8th, an amp
  that holds, then drops.
- **The new kick** (dsp/Kick.h): a clean sine with a snap (fast) and a sweep (slow) in pitch; the
  sweep's Curve from bending early (your kicks) to a straight line (Kick 3's); an amp that holds,
  then fades with a shape; Sub (below about 90 Hz) and Warmth (a pure 2nd harmonic); a click
  layer (level, tone, length) kept under 6 kHz; Drive at 0 (clean) unless you want it. It still
  ends within an 8th note: Hold and Fade shorten in proportion when they would run past it.
- **The Kick section**: three rows: Pitch (Tune, Snap, Snap time, Sweep, Sweep time, Curve),
  Amp and tone (Hold, Fade, Shape, Sub, Warmth), Click and out (Click, Tone, Click time, Drive,
  Level). The picture draws the pitch and, new, the amp; live, the beat as played, with BASS.
- **Presets**: Rolling (Saar k1), Deep (Saar k2), Laser (Saar), Tight roll, Prog long, Kick 3
  start, Goa 909 (the old sound), Driven. The default is Rolling.
- **How close** (the same measurement, Elementary's own output against the originals): k1
  2.3 dB, k2 2.0 dB, lazer 2.2 dB on average across the bands (rc.2's presets: 9-17 dB), with
  fewer harmonics than the originals (3rd harmonic -62 to -70 dB against -49 to -56).
- The rc.2 Factors Punch, Boom and Length are gone (no backward compatibility before v2.0).

## v1.7.0-rc.2 (the Kick, part 2: Saar's notes on rc.1)

- **Laser kicks.** Punch now reaches a laser zap: the snap starts up to 84 semitones above the key
  (about 6 kHz at F1) and falls in 1.2 ms; Length goes down to a quarter of a 16th. Boom 0 is a
  shorter, tighter drop.
- **Smoother, cleaner** (Saar: "dirty at the end"). The click is now the pitched snap itself; the
  noise is only a breath of air, band-passed to 2-9 kHz and 20 dB quieter (it was full-band hiss
  up to -6 dB at Punch 100). The drive is a soft clip with unity gain for quiet signals: it
  squeezes the loud start and leaves the tail clean (before, the level-matching lifted the tail
  by up to 18 dB). A soft safety knee keeps the kick under 0 dBFS before the master gain.
- **Balance.** Measured across each Factor (RMS over an 8th at 145 BPM): Drive's loss is made up,
  Length is made up by 60% (a laser kick still sounds smaller). The level now moves at most
  2.4 dB across any one Factor and 2.5 dB at any corner (Drive alone moved it 7.5 dB, Length
  8 dB). The default is 3.4 dB quieter than rc.1's, so it never reaches the safety knee; Level
  has the room.
- **Kick presets** in the Kick section: Full-on (the default), Laser, Tight click, Zap, Prog boom,
  Goa 909, Driven, Soft round. They set Punch, Boom, Length and Drive; Tune and Level stay. The
  menu shows the preset the knobs match, else Custom.
- **Red.** The Kick section is red; its waveform deep red; the KICK title lights red.
- **Live picture.** While the kick plays, the beat is drawn as the engine plays it, sweeping
  left to right with a playhead. **BASS** adds the bass over it (blue), and shades red where the
  two cancel each other (the bass's lows against the kick, over about one cycle of the tail, where
  both carry weight). When nothing plays, the hit as the settings make it, with its pitch.
- **Off by default** (Saar). Switch it on with KICK.
- Studied Sonic Academy KICK 3 (Saar's kick synth) from its product page and reviews: its
  distortion envelope (here: the clip acts on the loud start), its "Monitor your bass" and phase
  conflicts in red (here: BASS), its presets and phase lock (rc.3: Align).

## v1.7.0-rc.1 (the Kick, part 1: the sound)

The Kick arrives on Bassline and Acid: one instance plays the bass and its kick, so the kick follows
every bass change. Built from the research report "Psytrance kick and bass design" (2026-12-25).

- **A synthesised kick.** A sine whose pitch falls in three exponential stages onto the tuned note
  (a snap of 24-48 semitones over 2-5 ms, the body's drop of 12-28 semitones over 25-85 ms, a last
  bend of 2-6 semitones), a high-passed noise click, a soft-clip drive, at twice the host rate.
  A 0.2 ms ramp, a sag over 30 ms, a fall to -40 dB, then a fade to exact zero. Every hit is
  identical.
- **Tune**: the note its tail lands on, E1 to E2 (default F1, 43.65 Hz).
- **Kick Factors**: Punch (soft thump to a snappy, clicky attack), Boom (short, tight drop to a
  long, deep body), Length (the body rings 0.6 to 1.8 sixteenths of the tempo; the kick always
  ends within an 8th note, at any BPM), Drive (0 to 18 dB into the soft clip). And Level.
- **It plays on every beat while a pattern plays**: on Cubase's beat, or from the key on the
  pattern's own clock when Cubase is stopped. KICK on the panel's title and on the play strip
  switches it on or off (on by default; Lead and Pad have no kick).
- **Output 2.** Switch on Elementary's second output ("Kick") in Cubase and the kick moves to its
  own channel; otherwise it plays on output 1 with the bass. It is dry: no gate, delay or reverb.
- **The Kick panel** (top of the Synth section): one beat drawn, the hit's waveform, its pitch
  falling onto the key (dashed), the four 16ths, and where the body and the kick end in ms and
  sixteenths.
- Measured at 145 BPM: kicks exactly a beat apart; the tail at 43.9 Hz for F1 (43.65), 49.3 for
  G1, 55.3 for A1; at Length 100 it ends at 193 ms (an 8th is 207 ms), 216 ms at 128 BPM (234);
  output 2 carries it and output 1 is then unchanged; the same at buffer sizes 512, 333 and 64.
- Next, rc.2: the pair. Generate kick, the bass ducking under the kick's own envelope, Align and
  Gap, and the Kick + Bass scope.

## v1.6.0-rc.4 (cosmetics, Saar)

Layout and look only; nothing plays differently.

- **One page, Synth always open.** The Advanced row and its Open/Close synth are gone: Perform on
  top, the trance gate, the modulators and the four synth columns always under it. The Perform
  section leaves the trance gate's title in sight, so the page shows there is more below.
- **View: SYNTH | LAB.** The Perform button is gone (the stable build, which has no Lab, has no
  view switch at all). A project's saved scroll position still comes back.
- **The trance gate's title is its on/off.** The separate ON button is gone; TRANCE GATE lights
  (dark, LED on) when the gate is on.
- **Latch is a switch** on the play strip, its name above a sliding pill; same parameter.
- **The trance gate and the modulators line up with the columns below:** their border is the
  Filter | Envelopes border. The modulator rows gave the tags 12 px (Shape and Rate menus a little
  narrower), so tag names stay readable.

## v1.6.0-rc.3 (Length as a modulation target)

The last part of the v1.6 fixes.

- **SEQ/ARP Length as a target.** Any LFO or Velocity row's + menu, under Play: Length. It is read
  at each step the SEQ or ARP plays, so the notes breathe from staccato to legato with the song.
  - An LFO is read exactly where the song is at that step (a retriggered LFO restarts on the step
    itself, so it gives its start value). Velocity is the step's own: accents play longer (or
    shorter, with a negative depth).
  - An envelope is not offered: it restarts with every step, so it has nothing to say.
  - One value per step, so a route's Smooth does not apply here.
  - Works on every element, the Pad's chords included; a tie ("~") still holds to the next step.
  - The Length slider shows the range its modulators sweep as a bar under it.
- Measured (2 bars at 145 BPM, Length 50%):
  - square LFO, 1 bar, depth 40%: first half of each bar 0.88 of a step, second half 0.12;
  - Velocity at 60% on Acid's SEQ A (Length 30%): accents 0.87 of a step, plain steps 0.59;
  - the same notes at buffer sizes 512, 333 and 64 (difference 0).

## v1.6.0-rc.2 (a loud-noise fix, per-note modulation, Velocity, the sub's FILTER switch)

- **Fixed: the sudden loud white noise** (Saar: switching Acid to Lead, once after an upgrade).
  The delay line under the echo, the reverb and the Ensemble worked out where to read in float.
  Just behind the write point the position rounded up to exactly the buffer's length, and the
  read went one sample past the end of the buffer: whatever memory lay there (sometimes huge,
  sometimes not a number) went into the echo or the reverb and rang until it died away. Rare,
  and it depended on what the computer had in memory, which is why it came and went.
  - Found with a stress run: notes, element switches applied over several blocks, and buffers
    split at random sizes the way Cubase splits them at automation. About 4% of runs blew up;
    the address checker named the line. After the fix: 600 runs under the checker, clean; none
    blow up.
  - The read now counts whole samples in integers, and a delay that is not a number reads 1.
  - A safety net: if a value that is not a number ever reaches the output again, that moment
    goes silent and every unit starts afresh, instead of ringing at full scale.
- **Per-note envelopes.** An envelope row has a NOTE switch, on for new envelopes. On Cutoff,
  Pitch, Osc mix, Width and Volume each note now has its own envelope: a new note no longer
  restarts the sweep of one still ringing. On a knob (Resonance, Delay mix, ...) it follows the
  newest note, since a knob is shared. NOTE off: one envelope for all, restarted by every note,
  as before.
  - Measured, two overlapping notes: played together they equal each played alone and added
    (-94 dB difference) with NOTE on; -8 dB with NOTE off (the second note reopened the first).
- **Velocity as a modulator.** + ADD MODULATOR > Velocity adds a VEL row: soft to hard, left to
  right on the scope, with a dot at the last note. Each note uses its own velocity on the five
  per-note targets; a knob follows the newest note. It takes one of the four modulator slots.
  - VEL on Volume 100%: velocity 127 against 40 is 15 dB apart (5 dB without it).
  - VEL on Cutoff 80%: a hard note is 8 dB brighter than a soft one.
- **Sub FILTER switch** (Saar). On (default): the sub goes through the filter, as before. Off:
  it joins after the filter, so the lows stay solid while the filter sweeps the oscillators.
  Below the filter's saturation the switch keeps the level (0.2 dB); at full sub level the sub
  after the filter is about 1.8 dB louder, because it skips the ladder's saturation.
- CPU, Pad 8-note chord: 13.0% with a NOTE envelope on Cutoff and Pitch and Velocity on Volume,
  12.7% without.
- Every element still renders identically at any buffer size, with per-note routes too.
- Parameters: mod1-4.perNote, sub.filter (v1.6 hint).

## v1.6.0-rc.1 (fixes: quick ones)

The first part of the v1.6 fixes, as specified (Saar, 2026-12-14). v1.5.2 was tested first.

- **Isolator "Kill".** An Isolator EQ band turned fully down reads "Kill" instead of
  "-12.0 dB" (it is silent there). Tone mode still reads in dB.
- **Fine adjust on every ADSR graph** (Amp, Filter, the mod envelopes, the gate):
  - Shift-drag moves a corner at a tenth of the speed.
  - Double-click a corner to put its stage back to the default (the knee: decay and sustain).
  - Corners now follow the mouse's movement instead of jumping to it.
- **More targets than fit.** An LFO or envelope row keeps its tags readable: when more targets
  are connected than fit, the last column becomes a "+N" chip. Click it for the list, then pick
  one for its depth and smooth, as its tag would. Before, the tags shrank until they could not
  be read.
- **Smoother modulation on knobs.** A modulator on a knob (Osc level, Delay mix, and so on) now
  moves it every 32 samples instead of every 256, and the oscillator, sub and noise levels glide
  over about a millisecond.
  - Measured with a 1/32 LFO on Osc 1 level, energy above 600 Hz: -45.9 dB of the sound. The same
    LFO on Volume (every sample, the ideal) gives -47.9 dB, and no modulation -50.0 dB.
  - CPU on a Pad 8-note chord with Movement 100: 12.6% against 12.4% with Movement 0.
- **The same sound at every host buffer size.** Elementary now renders sample-for-sample the
  same whatever block size the host uses: every element at 512, 333 and 64 samples, the SEQ and
  the gate on, a difference of 0.000000. Before, Acid differed by up to 0.0006 (0.0028 at v1.2).
  Four causes, each fixed:
  - the Distortion's level make-up read Drive at the end of each block;
  - delay and reverb Mix (and the Ensemble's and the Vowel's) glided across each block. They now
    glide at a fixed rate (10 ms end to end);
  - the Vowel's glide restarted on each block;
  - a SEQ step that fell on a block's last fraction of a sample played a sample early. The SEQ's
    own clock also counts samples now instead of adding up block lengths.
- **Popups in a resized window.** Every popup (the + target menu, the "+N" list, the preset
  menu) and the depth callout opens from its control's on-screen area, which follows the window's
  size. Checklist for Cubase below.

Cubase checklist (window at its smallest and largest, drag its corner):
1. Click + on an LFO row: the target menu opens under the +.
2. Click a target tag: the depth and smooth callout points at the tag.
3. Click the preset name: the preset menu opens under it.
4. With four or more targets on one LFO, click "+N": the list opens there.

## v1.5.2 (cleanup: no backward compatibility before v2.0)

Saar (2026-12-14): "never make an effort for backwards compatibility in these stages", and remove
the "Classic" patches. v1.5.1 was tagged final on its rc.1 code first ("everything so far is
tested").

- **Removed:** every layer that kept older projects sounding as they did:
  - the Classic unison engine and `osc1.unison` / `osc2.unison`. The Unison knob is 1 to 10 voices,
    as it already was for new sounds; the oscillator display shows that count;
  - Send for delay and reverb (`fx.space.mix`, the "Mix as" menu). Mix is always dry/wet, delay
    into reverb;
  - the Classic trance gate (`gate.mode`, `gate.attack`, `gate.release`, the ADSR/Classic buttons
    and Classic's sliders). The gate is the ADSR gate with ties;
  - `lfoN.syncRate` and `fx.delay.syncTime`. The LFO Rate menu itself now runs from 16 bars to
    1/32, and Delay Time from 1/32 to 1/1;
  - the retired `lfoN.depth` / `lfoN.target` and every state migration (schema 5).
- **Renamed:** EQ Mode "Classic" is now "Tone" and Chorus Mode "Classic" is now "Chorus". Both
  modes of each are real sounds, so they stay.
- **Defaults** are the new-sound values: EQ Isolator, 1 unison voice.
- **Older projects and presets:** saved LFO rates and delay times now point two (LFO) or one
  (delay) items earlier in the longer lists, and removed parameters' automation stops acting.
  Re-pick them where it matters.
- Docs: DAW_COMPATIBILITY.md section 0 (the rule until v2.0).

## v1.5.1-rc.1 (the gate's envelope like the rest, longer LFOs, wider delay)

- **The trance gate's ADSR is drawn like every other envelope:** the draggable graph (drag the
  corners, as on the Synth page) with Attack, Decay, Sustain and Release knobs under it, and Swing
  and Mix knobs beside them. Classic mode keeps its sliders.
- **LFOs run to 8 and 16 bars** (the Rate menu now goes from 16 bars to 1/32).
- **Delay Time reaches 1/32 and 1/1.**
- DAW: the old Rate and Time menus cannot grow (Cubase stores a menu as a share of its length,
  so adding items moves every saved automation point). Each has a new menu behind it with the
  full list (`lfoN.syncRate`, `fx.delay.syncTime`). At "Classic", what every older project loads
  with, the old menu decides, its automation included; choosing from the menu switches to the new
  one. Older projects render identically.

## v1.5.0 (final)

Tagged on the v1.5.0-rc.2 code. Saar compared it against Cubase's Padshop: the waveforms match in
movement type and shape, the stereo movement looks good, and the trance gate is cleaner.

## v1.5.0-rc.2 (Pad after the first listen, and a new trance gate)

Saar's listening notes on rc.1, each checked in the code and measured first:

- **"Not full enough, hardly any bass."** Found three causes. The Pad started with a 150 Hz low
  cut. The Vowel filter also filtered the low end (its first formant sits at about 800 Hz on
  "ah"). And the recipe's "cellos" layer was never built. Now:
  - the low cut starts at 60 Hz;
  - the Vowel only sings above about 220 Hz, and the lows pass under it untouched;
  - Tone drives the sub as an octave-down layer under every note, fuller at the strings end,
    lighter toward air.
  - Measured: the energy under 200 Hz on an A minor chord is now -4.4 dB of the total.
- **"The filter's motion doesn't cover the range, and there's a re-trigger effect."**
  - SEQ A ("Held") struck the chord again every bar, which restarted any filter envelope. Now a
    tie that runs into another tie holds the chord as one long note. Measured with the filter
    envelope up: no difference at the bar line against the same chord held by hand.
  - Movement was a small random wander. It is now a looping sweep, as Saar described it:
    at 0 the sound is flat; turned up, the filter rises and falls smoothly over each cycle,
    locked to the bars. At 100 the cycle starts dark (about 300 Hz on the Cutoff knob) and opens
    past Tone's setting.
  - The cycle is 1, 2, 4 or 8 bars; click the line under the Movement fader to choose. It is
    saved and automatable (`pad.sweep.length`).
  - Measured: brightness goes 0.03 to 0.17 to 0.04 over a 4-bar cycle, with no steps.
- **"Width makes the sound a bit dirty."** The Ensemble swung the pitch about 16 cents each way
  on both its LFOs. That is cut to about 6 + 4 cents at the Pad's depth. Width now gets its spread
  from stereo width, not detune: 3 to 7 voices at 4 to 14 cents (was 3 to 9 at 6 to 26).
- **Trance gate, rebuilt** (model: Kilohearts' Trance Gate). New Mode: **ADSR**.
  - Each step that plays starts an amp envelope with Attack, Decay, Sustain and Release in
    milliseconds. The envelope starts from where the gain already is, never jumps, and has a
    1 ms minimum, so steps cut cleanly.
  - **Drag across steps to tie them** into one long step (drawn with a bridge). Click a tied
    step to untie it.
  - Your step editor, Rate, Steps, Swing and Mix stay as they were.
  - New sounds start on ADSR. Older projects keep the Classic gate (Mode: Classic).
  - Measured on a sine: no extra highs from the edges. Tied steps decay once (to 30% by the
    third step); untied steps start again.
- **CPU** (this build machine): an 8-note chord about 11%, a 4-note chord about 6%.
- **Parameters** (appended): `pad.sweep.length`, `gate.mode`, `gate.env.attack`, `.decay`,
  `.sustain`, `.release`, `gate.tie.1` to `gate.tie.64`. Older projects render identically.

## v1.5.0-rc.1 (Pad: the divine pad)

Saar: the Pad is crucial to his workflow; "a good string pad but also angelic". The recipe is in
the design doc ("v1.5 Pad: the divine-pad recipe"): string machines, choir pads and 90s trance
pads, since no artist settings for Astral Projection or Man With No Name could be found.

- **The Pad tab works.** Five Factors:
  - **Tone,** strings to angelic: warm strings at 0 (saws through the ensemble), a choir in
    the middle (the new Vowel filter on "ah" with a breath of noise), angelic air at 100 ("ee",
    a brighter filter, more of the octave layer and more breath). Level within 1.4 dB end to end.
  - **Width:** Smooth unison from 3 to 9 voices, detune, stereo width and the ensemble's mix.
    Side/mid from -15.7 dB to -5.5 dB, level within 3.2 dB.
  - **Movement:** the cutoff and the vowel drift along the song (one cycle in 8 to 32 bars, on
    the song grid like Acid's Evolve, so an export plays what was heard). Measured over a
    minute: brightness swings 3.7 dB at 100, 0.7 dB at 0.
  - **Swell:** attack and release in beats, from instant to two bars (at 145 BPM the chord
    is within 3 dB of full after 1.8 s at 100). Follows the tempo.
  - **Space:** a long bright hall with a soft quarter-note echo; the shimmer rises past the
    middle.
- **Hold a chord, the SEQ rhythms it.** On the Pad every SEQ step plays the whole held chord.
  - SEQ A, B, C per genre: held chords (one a bar, or every half bar), offbeat pulses,
    syncopated holds, stabs and gated 16ths.
  - In a Pad pattern, "~" holds the chord until the next step that plays. A held chord struck
    again by the next bar sounds unbroken (measured within 0.64 dB of the same chord held by
    hand), and while a chord holds, changing the chord is heard at once, not a bar later.
  - ARP on the Pad uses the Lead's arpeggios.
- **New units (on any element; off by default, so older projects are unchanged):**
  - **Chorus Mode: Ensemble,** the string machine's three-line ensemble (a slow and a fast
    LFO a third of a cycle apart on each line). Classic is the chorus as before.
  - **Vowel** (Vowel and Mix): a formant filter, oo-oh-ah-eh-ee, once on the mix. An auto level
    keeps every vowel at the same loudness (measured within 1.3 dB).
  - **Shimmer** in the reverb: an octave up inside the reverb's loop, so the tail rises
    (measured: the octave above in the tail +17 dB against no shimmer). Stable at 100% with the
    largest size; dies away.
  - **Low cut** in Master: a 12 dB high-pass, so a pad stays out of the kick and the bass.
- **The Pad sound:** two saw stacks (Osc 2 an octave up), free-running phases, a 12 dB low-pass
  with no envelope, a held amp, 16 voices, Ensemble, low cut 150 Hz, low mono 250 Hz, a whisper
  of vibrato, no space ducking, Mix as Blend. A re-struck note picks up its own ringing voice,
  so long releases never stack two copies of a note.
- **CPU** (the build machines, 48 kHz, share of one core): an 8-note chord 13 to 19%, a 4-note
  chord 7 to 10%, idle under 2%. The plan's 6 to 10% for 8 notes was low; check Cubase's meter.

## v1.4.1-rc.1 (bypass for LFOs and envelopes)

- **Each LFO and envelope row has a bypass button,** a power symbol next to its name. Off: the
  targets go back to where their knobs stand. Measured: the sound is identical to having no
  modulator. The modulator, its settings and its connections all stay. The row fades
  (controls and tags) while bypassed; click again to bring it back.
- Saved with the project, and automatable (`modN.bypass`).
- Older projects load with nothing bypassed (v1.0.1 project: within 0.000002).

## v1.4.0 (final)

Tagged on the v1.4.0-rc.2 code when Saar approved the Lead.

## v1.4.0-rc.2 (Lead: slides and accents that speak, POLY / MONO on Perform)

Saar: the SEQ's accent and slide did nothing on the Lead. Measured why: in poly a slide only
overlapped two voices and every new note glided anyway (so slides sounded like plain steps), and
an accent was just a harder velocity (+2 dB), lost under the stack and the effects.

- **POLY / MONO on the Perform page,** next to the SHAPE header. It sets the Voice mode; Mono is
  legato. Where a Factor sets the mode (Bassline's and Acid's Slide), choosing takes it over, as
  grabbing a linked knob does.
- **Mono on the Lead works like a 303:** a marked slide connects (no new attack) and glides, at
  the time Expression sets; plain steps start fresh and straight.
- **Poly with the SEQ playing:** a slide moves its own voice to the next note and glides; plain
  steps start straight. Notes played on the keys keep Expression's poly glide.
  - Measured on A3 sliding to A4: 309 Hz in the first 25 ms and 403 Hz by 50 ms, in both modes.
    A plain step to A4 is at 440 Hz from its first cycle.
- **Lead accents hit harder:** more filter envelope, a snappier filter decay, and up to about
  +5 dB at the default Bite (up to +7 dB) applied after the drive and the Distortion. Bite now
  also drives the Accent knob, so
  accents grow with aggression.
  - Measured on alternating steps: mono +6.6 dB. Poly at the attack: +2.4 dB, because the
    previous notes' release tails ring under the plain steps. Use Mono, or a shorter Shape, for
    303-style accents.
- **Lead patterns:** an accent on most beats and a few slides.
- The level carried after the drive now follows the louder voices, not simply the most accented
  one, so a plain note doesn't inherit the last accent's gain in poly. Acid (one voice) is
  unchanged.
- Bassline and Acid render as before (v1.0.1 project: within 0.000002).

## v1.4.0-rc.1 (Lead)

- **The Lead tab works.** Click LEAD: a melodic lead built on the triumph-lead recipe (Saws, in
  the design doc). Each element keeps its own sound, saved in the project. The Lead sound:
  - a saw stack on Osc 1, with Osc 2 an octave up for the layer;
  - an open 24 dB ladder filter;
  - poly (Saar's choice), with glide from the Expression Factor;
  - a ping-pong delay at a dotted 8th into the hall, Mix as Blend;
  - SEQ A on: hold a key and the line plays.
- **Lead's five Factors** on the Perform page:
  - **Saws:** one saw, then 3 voices by 30%, 5 to 7 by 70% and 10 at full. Detune goes from 6 to
    28 cents and the width opens. Past 30%, the octave layer fades in to half level. Measured:
    the level stays within 1.6 dB from 1 to 10 voices.
  - **Bite:** soft to aggressive. The filter opens from 800 Hz to about 11 kHz (the genre sets
    the start), with some resonance and drive. Level held within 1 dB.
  - **Shape:** pluck to held note (amp and filter envelopes together). Measured: 14 dB more
    level half a second into a held note.
  - **Expression:** delayed vibrato and glide. Notes start straight; held ones then sing (up to
    about 22 cents at 5.5 Hz, after 250 to 450 ms). In poly, a new note glides in from the last
    one (poly glide, Lead only, arriving in about 80 ms at full).
  - **Space:** delay and reverb from upfront to far away (18 dB more tail at full).
- **New: Vibrato** (Synth section, under Voice): Depth, Rate and Delay, for every element.
  It's off (depth 0) in every older sound.
- **Lead patterns:** SEQ A, B, C and ARP A, B, C for each genre:
  - Goa: minor and Phrygian 16th runs;
  - melodic techno: short motifs with room;
  - trance: gated arps and an anthem line.
- Lead presets live in Presets/Lead. The sound line describes the lead ("Detuned Goa lead").
- On the Perform page, a Factor that moves no Shape knob now says how many Synth-section knobs
  it drives ("4 synth knobs").
- Fixed (since v1.2): a project whose own links were all off still got the Factors' loudness
  trim, because newer link switches default to on. Only links the element's Factors drive count
  now.
- Bassline and Acid are unchanged (v1.0.1 project: within 0.000002).

## v1.3.2 (final), v1.3.1 (final)

Tagged on their rc.1 code when Saar moved on to the Lead.

## v1.3.2-rc.1 (delay and reverb Mix as in other synths)

Saar: "our 100% wet is 50% wet in any other synth". Measured, and he was right on the number:
our Mix was a send: the dry note always stayed at full level and 100% only added the effect,
which sat about 9 dB (delay) and 12 dB (reverb) under the dry. In most synths Mix is a dry/wet
crossfade, where 50% gives exactly that balance and 100% is all effect.

- **New: Mix as Blend** (menu in the Reverb row, "Mix as": Send / Blend).
  - Each effect's Mix is a dry/wet crossfade (equal power, so 50% doesn't dip): 0% dry, 100% all
    effect.
  - Delay feeds the reverb, as in most synth effect chains, so the echoes get the reverb too.
  - Measured on a note: at 50% the direct sound is 3 dB down and the effect is where 100% used to
    be. At 100% the direct sound is gone (-39 dB delay, -26 dB reverb, what remains is the effect
    itself).
  - Ducking still dips the effect while the dry plays; the lows are still cut going into both.
  - Mix moves glide smoothly.
- **Send stays** as it was for every project saved before v1.3.2 (they load on Send and sound
  the same). New sounds and Init start on Blend.
- Bassline and older projects unchanged (v1.0.1 project: within 0.000002).

## v1.3.1-rc.1 (one page; Gain next to the BPM)

- **One page instead of the Perform/Synth tabs.** Saar: going back and forth to the Synth page
  was friction.
  - The Perform view sits at the top. Its Advanced row now opens and closes the **Synth section**
    right under it, on the same page; scroll down to it.
  - Linked knobs there follow the Factors live, so a Factor move shows its knobs moving below.
  - The SEQ/ARP strip and the keys stay put while the page scrolls.
  - The view switch still works: PERFORM goes to the top, SYNTH opens the section and scrolls to
    it, LAB (dev build) is its own view as before.
  - Starts closed. Whether it is open, and where the page is scrolled, are saved with the project
    (like the window size), not in presets. A project saved on the old Synth page opens with the
    section open and in view.
- **Gain in the header,** in the BPM box: the overall gain (the same Master Gain as the Master
  knob, so automation and projects are unchanged). Drag up or down; double-click for -6 dB.
- Element tab tooltips: Lead arrives in v1.4, Pad in v1.5.
- No change to the sound (v1.0.1 project: within 0.000002).

## v1.3.0 (final)

Tagged on the v1.3.0-rc.1 code after Saar's sound check (unison and chorus).

## v1.3.0-rc.1 (Smooth unison, tight Supersaw)

Saar: the unison sounded "a bit unexpected, missing smoothness", wanted up to 10 voices and a
tight Supersaw. Measured first (unison harness, 110 Hz saw, detune 25 cents):

- **What was wrong.** The voices were spaced evenly in pitch, so every voice lined up again once
  per beat cycle and the whole stack pulsed. At 7 voices the level dipped 10 dB every cycle
  (flutter 0.34); with Reset (the default) 14 dB (flutter 0.56).
- **Smooth unison, 1 to 10 voices.** The Unison knob now has up to 10 voices:
  - The voices are spread unevenly, denser near the centre, so no beat period is shared.
  - Reset starts them at phases chosen to keep the first seconds even.
  - Each pair goes to opposite sides, so both ears hear flat and sharp voices.
  - The outer voices lose most of their fundamental, so the low end is one steady voice.
  - Measured at 7 voices with Reset: flutter 0.13 (was 0.56), dips 6 dB (was 14 dB). At 10
    voices: 0.15. Free running: 0.15 (was 0.34).
  - The level stays within 0.5 dB from 1 to 10 voices (before: 2 dB lower from 3 voices up).
  - Turning the knob fades voices in and out (about 20 ms) instead of switching them.
- **Tight Supersaw.** The JP-8000's seven uneven voices now have the same steady low end and
  start phases. Flutter at detune 50: 0.16 with Reset (was 0.31), 0.12 free (was 0.28). The
  note-to-note attack spread when free running is halved (0.10, was 0.21).
- **Older projects keep their sound.** They load with the Unison knob on **Classic** (the old
  unison, as saved). Turn it to switch that oscillator to the Smooth unison. New sounds and Init
  start Smooth.
- Bassline and Acid projects render as before (v1.0.1 project: within 0.000002).
- CPU: 10 voices cost about 40% more than one voice on a 4-note chord (2.6% of a core).

## v1.2.0 (final)

Tagged on the v1.2.0-rc.4 commit after Saar's Cubase check on the music Mac.

## v1.2.0-rc.4 (Distortion unit; the space bar stays Cubase's)

- **New Distortion unit** (Synth page, EFFECTS, under Drive): **Type**, **Drive** (+0 to +40 dB),
  **Tone** (dark to open) and **Mix** (clean to fully distorted). Six styles, each with its own
  harmonic fingerprint (measured on a 220 Hz tone):
  - *Overdrive* (Tube Screamer): lows stay clean, the mids clip softly.
  - *Hard clip* (RAT): big gain into hard diodes, the top end closing as the gain rises.
    Acid's default.
  - *Fuzz* (Big Muff): two clipping stages and scooped mids.
  - *Tube amp*: two triode stages and a speaker's roll-off, rich in even harmonics.
  - *Rectify*: partly folded to an octave up, buzzy and gnarly.
  - *Bitcrush*: fewer bits and a lower sample rate, the lo-fi sampler grit.
- It runs at 8x the sample rate: on a 3.3 kHz tone at full drive the aliasing sits 34 to 46 dB
  under the sound (without oversampling: 13 to 17 dB).
- **Auto level:** it works on the sound at a fixed level and gives it back as loud as it came
  in (+1.3 dB at full Drive). Drive changes the character, not the volume. Mix blends the clean
  sound back in phase.
- **Acid's Dirt now drives the Distortion:** it blends in over the first half and its Drive goes
  from +6 to +40 dB. The old Drive stays as a touch of tube warmth. Measured: Dirt 0 to 100 within
  about 2.5 dB, peaks under 0.86 even with Squelch at full, accents still about +6.8 dB.
- Drive's **Boost** is no longer moved by Dirt; it is your own knob on Acid.
- **Fixed: Acid faded in over about two bars after pressing play** (the auto level settled
  slowly). It is now at full level from the first bar.
- **Fixed: the space bar in Cubase.** In a DAW, clicking in Elementary's window no longer takes
  the keyboard, so Cubase's shortcuts (space = play/stop) keep working while the window is in
  front. The standalone app is unchanged: space releases the latch, computer keys play notes.
- CPU: Dirt at 100 about doubles Acid's cost (about 4.5% of one core at 48 kHz in a release
  build); with Mix at 0 the unit costs nothing.
- Bassline is unchanged: a v1.0.1 project renders within 0.000002 of v1.0.1.

## v1.2.0-rc.3 (Acid: kill EQ, real slides, levelled Dirt, accents through the drive)

Saar's listening notes on rc.2, each confirmed by measurement first:

- **EQ: Isolator mode.** Measured: with all three bands at -12 the Acid line only dropped 5.9 dB
  (gaps near 250 Hz and 2.5-4 kHz). New EQ **Mode** menu: *Isolator* splits the sound at 250 Hz
  and 2.5 kHz with no gaps; a band follows its dB down to about -6, then fades to silence at
  the bottom. All three down is silence. New sounds start on Isolator; saved projects keep
  *Classic*, the old EQ.
- **Slides connect.** Every slide marked in the SEQ now plays at any Slide setting, legato (no
  new envelope). Only slides glide: a plain note jumps straight to its pitch (before, every
  note glided a little and, low down, the slides were dropped). Slide sets the glide time in
  fixed time like a 303: there in about 45 ms at 0, about 150 ms at 100.
- **Dirt keeps the level.** Measured: Dirt 0 to 50 used to jump the level 17 dB, because the
  drive mostly worked as a gain on Acid's quiet line. Acid's drive now runs the line at a fixed
  level and gives it back as loud as it came (auto level, like Acid V's "Auto"): Dirt 0 to 100
  now spans about 2.5 dB, and Squelch about 2 dB. The Dirt curve is gentler low down; Boost
  starts at 40%.
- **Accents survive the drive.** Part of an accent's level is now applied after the drive (as a
  303 into a pedal), so distortion no longer flattens it: accented steps are about +6 dB at
  Accent 100, still flat at 0. Played keys accent from velocity ~76 to fully at ~121 (before,
  below 102 gave none, so the Accent knob did nothing from the keyboard).
- **Env Amount reaches the whole Cutoff travel.** rc.2 capped it at 6 kHz on Acid (only LFO
  routes should stop there) and scaled plain notes by 0.7. At 100% from 20 Hz it now opens to
  the top. The Squelch Factor keeps its sound.
- Bassline is unchanged: a v1.0.1 project renders within 0.000002 of v1.0.1.

## v1.2.0-rc.2 (Acid: harder, louder accents, LFOs you hear)

Saar's five points after rc.1, checked against Arturia's Acid V manual and measured:

- **LFOs move Acid's filter audibly.** A Cutoff route on Acid now sweeps up to 6 kHz instead of
  20 kHz, so going up sounds brighter rather than thin. Square LFO at +80%: spectral centroid
  about 2,000 → 3,000 Hz; at -80% down to about 900 Hz.
- **Sequencer accents play.** Accented steps are always velocity 127 and plain steps 96, as on
  a 303, whatever key holds the pattern. Before, a hard-played key made every step "accented".
- **Accent is much stronger.** As on the 303 (and Acid V), an accent is louder and its filter
  hit is shorter and harder. Accent Factor at 100: accented steps about +3 dB over plain ones
  (0.3 dB at 0), with a deeper, snappier envelope and a stronger accent sweep.
- **Dirt gets a Boost.** New Drive **Boost** knob (Synth page, Drive cell): a pre-gain of up to
  16x into the clipper, with the lows partly kept clean and a post filter to tame fizz, level
  compensated. Acid's Dirt drives it from about 15% up. Dirt 100: crest factor 2.7 → 1.7, four
  times the energy above 3 kHz.
- **Wider Factors.** Squelch now reaches resonance 0.97 and full envelope depth, with the
  cutoff dropping two octaves; filter decay 150 to 800 ms; Dirt also pushes the filter's own
  drive. Loudness is trimmed so the Factors don't jump the level.
- Bassline is unchanged: a v1.0.1 project renders within 0.000002 of v1.0.1.

## v1.2.0-rc.1 (Acid)

- **The Acid tab works.** Click ACID: a 303-style line. Click BASSLINE to go back. Each element
  keeps its own sound, saved in the project: the first visit to Acid starts from the Acid
  sound (one saw into the Diode 18 filter, no sub, SEQ A on, hold a key), and switching back
  and forth never loses either. The genre stays as the header shows it.
- **Acid's five Factors** on the Perform page:
  - **Squelch:** resonance and envelope depth rise together while the cutoff comes down.
  - **Accent:** owns the accents, as on a 303: flat at zero, about +4 dB and a much deeper
    filter hit at full, and the accent sweep, where accents in a row push further each time.
  - **Slide:** glide time, legato, and how many of the pattern's slides play (none at zero,
    all from about 80%).
  - **Dirt:** the tube drive after the filter, a little into the filter, a touch of delay.
  - **Evolve:** cutoff and filter decay drift over 8 to 32 bars along the song position,
    on the engine's grid, so exports play what you heard.
- **Acid patterns:** SEQ A, B, C for each genre (nine 303 lines). Hand edits are kept per
  element. The ARP shares Bassline's patterns for now.
- The sound line describes the acid ("Squelchy, accented Goa acid"); Init gives the element's
  own sound; Acid presets live in Presets/Acid.
- Knobs an element's Factors do not drive are simply yours there (no link mark); Bassline's
  Factors never touch the new ones (accent, drive, delay mix).
- MOD: the tag's x is always visible; the row's x and + are the same square and stroke.
- Bassline is unchanged: a v1.0.1 project renders within 0.000002 of v1.0.1.

## v1.1.1-rc.2 (scope: drag the envelope, a colour per tag, all lines moving)

- **Drag an envelope on the scope:** the peak sets Attack, the knee Decay and Sustain, the end
  Release, like the Amp graph. The value shows while you hover or drag; each drag is one
  gesture, so Cubase records it.
- **Every tag has its own colour** (eight, by connection, so a tag keeps it): the tag, its
  line on the scope and its dialog match. No violet, which the MOD section is.
- **All lines move together:** every target of the modulator runs on the scope with its own
  dot; the focused one is bold and carries the real units.
- **Trance gate:** its steps keep their size next to the taller MOD section (they stretched
  in rc.1); the gate sits centred in the room.

## v1.1.1-rc.1 (the modulation scope)

- **Scope** under the MOD rows: the modulator's real shape (an LFO's waveform with a playhead
  moving through its cycle; an envelope's stages, labelled A D S R, with their lengths from
  the knobs). The focused tag runs on it as a line in its section's colour, exactly where the
  knob goes over the cycle, from the knob's position (dashed). Its other tags show as thin
  lines. On the right, in real units: the target, its max, now (live), min, and where the
  knob stands. Click a tag (or hover it) to put it on the scope; click a row for its modulator.
  A pointer marks the modulator shown, the focused tag gets a bold outline.
- **Rate in time:** the scope's header says what the rate means now: "1/16 = 125 ms
  8.00 Hz at 120 BPM", and whether the LFO swings one way from the knob or both ways.
- **Envelope rows** name their knobs: Attack, Decay, Sustain, Release (small labels above the
  values; the LFO's Phase too).
- **The tag dialog** shows the knob's real range at the depth set: "Cutoff 412 Hz -> 6.15 kHz".
- "+ ADD LFO / ENV" moved to the section's header (greyed when four are in use).
- The MOD section is taller (352 px at 100%); the trance gate's steps grow with it.
- Sound unchanged (old projects still within 0.000002 of v1.0.1).

## v1.1.0-rc.3 (tag dialog readable in the standalone app)

- Fix: in the standalone app the tag dialog drew dark with dark lettering (unreadable). It
  hung from the app's own window, which does not wear Elementary's look; it now hangs from the
  front panel (so it also scales with the window), and paints its own paper card underneath.

## v1.1.0-rc.2 (modulation: depth from the knob, smoothing, coloured tags)

- **Depth always starts from the knob.** New LFOs swing one way (UNI on): with the knob at 50%,
  +50% takes it from 50 to 100, -50% from 50 down to 0. Envelopes already did. UNI can still be
  switched off per LFO to swing both ways around the knob (projects from before v1.1 keep the
  polarity their LFOs had).
- **The tag dialog** has two sliders, one above the other: Depth (from the middle: right = up,
  left = down) and Smooth (0 to 2 s: how slowly the knob follows the modulator; turns a square
  LFO into a glide, or tames a fast wobble). In colour: the modulator's badge, the target in
  its section's colour, Depth filled in the target's colour, Smooth in the modulator's.
- **Tags** take the colour of the section their knob lives in (filter blue, oscillators yellow,
  amp and envelopes green, effects orange), line up in three columns from row to row, and use
  short names (full name, depth and smooth in the tooltip). The x shows when the mouse is on
  the tag.
- A new LFO or envelope starts from fresh settings, not what its slot had before.
- The Lab no longer names knob envelopes as a reason a render varies (they do not: the grid).
- Measured: smoothing keeps exports equal to playback (blocks 64-4096); all eight routes busy
  cost no measurable CPU (16 voices of dual supersaw: 29% of one core either way); a fast LFO
  on a level knob adds a faint zipper, about -69 dB under a pure sine (Smooth helps a little;
  the 5 ms steps stay; in the known issues).
- Drag-to-knob is dropped: the + menu and tags are the way (Saar). Next, v1.1.1: the envelope
  rows get A D S R labels and a small graph.

## v1.1.0-rc.1 (modulation everywhere, step 1)

- **The MOD section** replaces the three LFO rows on the Synth page. A new sound starts with
  two LFOs and no targets. "+ ADD LFO / ENV" makes another modulator, an LFO or an envelope,
  up to four. The x at the end of a row removes the modulator and its targets.
- **Targets as tags.** Each modulator shows a tag for every knob it moves. + opens a menu of
  every knob a modulator can reach (filter, amp, oscillators, mod envelope and voice,
  effects, duck and gate), and the new tag's depth opens right away. Click a tag for its
  depth (left = down, right = up, double-click = 0); its x removes it. A small bar in each
  tag shows its depth at a glance. Eight connections in all, shared by the modulators (the
  header counts them).
- **Envelopes as modulators:** attack, decay, sustain and release, starting on every note
  and releasing when the last key is let go. Up: a pluck on the cutoff, a swell on the
  reverb, a detune that opens with each note.
- **The knobs show it:** every knob a route reaches shows its range on the arc and a dot
  riding where the modulator has it now (LFOs in violet, envelopes in green).
- Where it applies: after the Factors, so a knob the Factors drive can be modulated too.
  Cutoff, Pitch, Osc mix, Width and Volume move every sample as before; every other knob
  every 256 samples (5 ms), on a grid tied to the song position, so exports match playback.
- **Old projects and presets sound the same:** each LFO's target and depth become a tag on
  load (measured within 0.000002 of v1.0.1). The old per-LFO Depth and Target parameters
  stay in Cubase's list as "(unused)".
- Next (v1.1.1): drag an LFO or envelope onto any knob, and set depth by dragging the arc.

## v1.0.1-rc.3 (Init by element)

- Init gives the default sound of the element you are on: the element and genre stay as they
  are (it used to reset them to Bassline and Goa too). The menu says which: "Init (the default
  Bassline sound)". Acid, Lead and Pad bring their own starting sounds here when they arrive.

## v1.0.1-rc.2 (presets: naming fixed)

- Fix: Save as opened the name box but it never took the typing, so SAVE stayed grey and the
  box could not be confirmed. The panel keeps every control off the computer keyboard (so the
  keys keep playing notes), and the name box was caught by that. It now takes the keyboard
  while it is open, and gives it back when it closes.
- The empty name box says what to do: "Type a name for this sound, then Return".

## v1.0.1-rc.1 (user presets)

- **Save your sounds.** Click the preset display for the menu: your presets, Save, Save as,
  Delete, Init (the default sound) and Show the presets folder. The arrows next to the display
  step through your presets (wrapping around).
- **A preset is the whole sound:** the Factors, every Link switch, every knob, the play strip and
  your edited SEQ patterns. Not saved in it: the standalone app's tempo, and the window's view
  and size. A preset made before a later version adds a parameter loads that parameter at its
  default, which is what that older version played.
- **Files** in ~/Music/Elementary/Presets/Bassline, one `.elmpreset` per preset, in the same
  format as a project's state (schema number and migrations), so they stay loadable forever.
  Copy them between machines or share them.
- The display shows the preset's name, then the Factors' description in small type. A `*`
  after the name means the sound has changed since you loaded or saved it; Save clears it.
- Naming happens on the display: type, Return (or SAVE). Typing an existing name turns SAVE
  into REPLACE. Delete asks on the display first.
- Loading moves each parameter as one gesture, so Cubase marks the project as changed (and
  records it in Write mode). The project remembers which preset it came from, and the `*`
  is right again when you reopen it. Cubase's own preset menu keeps working as before.
- Sound unchanged.

## v1.0.0-rc.1 (Bassline, release candidate)

The first stable release, once tested in Cubase. From here, projects saved with v1.0 open
and sound the same in every later version (docs/DAW_COMPATIBILITY.md: identity, parameters,
state and outputs are frozen).

- **Resizable window.** Drag the bottom-right corner: 70% to 160% of the design size, the
  proportions kept. Everything scales sharply (it is drawn at the new size, not stretched).
  The size is saved with the project and comes back when you reopen it.
- **Second output, "Kick" (silent).** Declared now so Cubase projects keep the same outputs
  when the Kick element arrives at the end of the roadmap: output 1 plays everything, as
  before; output 2 is off by default and silent if you activate it.
- The Acid, Lead and Pad tabs say when they arrive (hover them: v1.2, v1.3, v1.4).
- Under the hood: the window is now a thin resizable frame around the panel (FrontPanel).
- Sound unchanged from v0.13.1.

## v0.13.1 (version number and app icon)

- The version shows in the header, under the DEV tag (alone in the stable build).
- An app icon for the standalone app (macOS Dock and Finder; the plugin bundles carry it too):
  a black hardware plate with a cream panel, an LCD showing the resonant filter curve, and the
  five Factor colours. The dev build's icon has a DEV tag, so the two are told apart.
  Sources in resources/icon (1024 and 512 px PNGs; JUCE makes the .icns at build time).

## v0.13.0 (living visuals)

- **Edit from the big Perform graphs.** Drag anywhere on the filter graph: left and right sets
  the cutoff (it follows the mouse), up and down the resonance. A handle marks the peak. The
  amp envelope graph is now the draggable ADSR graph from the Synth view: the top corner for
  attack, the knee for decay and sustain, the end for release. Dragging a value the Factors
  drive takes it over in one gesture, like turning its knob.
- **The knobs show the modulation moving.** On each range arc a small dot rides to where the
  sound is right now: the filter envelope sweeping out and back on the Cutoff knob (orange),
  each LFO swinging (violet), each on its own ring. Kept gentle: the knob's pointer never
  moves, the dots glide (about 40 ms), follow the newest note only, and fade out when nothing
  plays. Cutoff (envelope and LFOs) and Osc 1 / Osc 2 Width (LFOs).
- The engine reports the newest sounding note's filter envelope and each LFO's position after
  every block (atomics; nothing locks).

## v0.12.0 (patterns by hand)

- **Pattern editor.** Click the SEQ display in the play strip and a step editor opens over
  the view: 16 steps on a semitone grid from -12 to +12 around the key you hold. Click a cell
  to put the step's note there, click the lit cell again for a rest, drag across to draw (or
  to erase, if the drag started on a lit cell). ACC and SLIDE under each step. A / B / C pick
  the slot and also play it, so you hear what you draw; RESET brings back the factory
  pattern; CLOSE or Esc goes back.
- **Each genre keeps its own A, B and C** (nine editable patterns per project). An edited slot
  shows an orange corner on its switch and "(edited)" in its name.
- **Saved with the project**, in the patterns' own notation (". 0! 0 12~ ..."); only edited
  patterns are written. State schema 3: a v0.11 project has none and plays the factory
  patterns. Editing tells the host the project changed, so Cubase asks to save.
- **Stopping the host ends a latched pattern**, so Cubase's space bar stops it too. Keys still
  held keep playing; Latch stays on for the next key. In the standalone app, where nothing
  else owns it, space stops the latch. The plugin never takes the space bar from Cubase.
- The audio thread reads each step as one atomic word: an edit while the pattern plays never
  plays half a step, and nothing locks.

## v0.11.1 (resonance that squeaks)

From Saar's note while testing v0.11: at a low cutoff with resonance all the way up there
should be a squeak. Measured first: there wasn't, mostly because of drive.

- **Drive no longer crushes the resonance.** The drive gain (up to 8x) went straight into the
  saturation inside the filter's feedback loop, so with the default patch's 33% drive a full
  resonance ladder at 1 kHz peaked +1 dB instead of +22 dB. Drive now saturates before the
  filter and is levelled back, so it colours the sound without choking the loop.
- **The last 10% of Resonance is the squeak zone.** Up to 90% is the classic range, ending just
  under the point where the filter sings on its own; from 90% to 100% the feedback climbs past
  it (ladder to 6, diode to 11), so the filter whistles at its cutoff over the note.
- **The diode filter's peak now sits on the cutoff.** A 3-pole cascade peaks at sqrt(3) x its
  pole frequency; its peak was landing at 1.7x the cutoff (495 Hz for 300 Hz).
- **SVF**: resonance reaches Q 20 (was 12.7), with its level pulled back as Q rises so it is not
  louder than the ladders. A state-variable filter does not self-oscillate here.
- Measured in the whole plugin (default patch, C2, cutoff 250 and 600 Hz), the resonant peak
  over the passband at 100% against 0%: ladder +16.6 -> +21 dB, diode +10 -> +26 dB. Both keep
  singing after the note stops at 100%. No clipping: output peaks stayed around -18 dBFS.
- The Perform view's filter graph uses the same mapping (drawn at the edge of self-oscillation
  in the squeak zone).

## v0.11.0 (the filter envelope rework)

From Saar's thesis that the filter envelope gave about 30% of the punch it should; measured
first, and confirmed (the sweep halved in 25 ms although Decay read 136 ms, and peaked at
2.5 kHz on a C2 bass).

- **The filter envelope moves along the Cutoff knob, Serum-style.** It starts where the knob
  stands; Env Amount 100% sweeps all the way to the end of the knob's travel (negative amounts
  sweep down to its start). Before, 100% was a fixed 6 octaves. Default patch, C2 note: peak
  2.5 kHz -> 6.1 kHz.
- **Filter env Curve** (new knob, default 40%): 0% = the old exponential fall, 100% = nearly
  straight, so the sweep is heard for the whole decay. Decay and release still arrive at their
  targets at the time on their knobs. Default patch: the sweep now halves after 59 ms (was 25 ms);
  brightness against no envelope at 10-30 ms 1.9x -> 4.0x, at 30-60 ms 1.4x -> 2.2x.
- **Key tracking is measured from C2**, not C4: a C2 bass hears exactly the cutoff shown (412 Hz
  on the default patch, it heard 206 Hz before); higher notes open up.
- **LFOs on Cutoff move along the knob too**: depth is a share of the travel left above (and
  below) the knob. New **UNI** switch per LFO: one way, up from the knob, instead of both ways.
- **The ranges show on the Cutoff knob**: an orange arc from the knob to the envelope's peak, a
  violet arc for each LFO's swing.
- **Draggable ADSR graphs** above the Amp and Filter env knobs (Synth view): drag the top corner
  for attack, the knee for decay (left/right) and sustain (up/down), the end for release. The curve
  drawn is the one the engine plays, Curve included. Dragging a Factor-driven value takes it over
  in one gesture, like turning its knob.
- **Level sliders**: each oscillator's Level moved out of the knob row into a bar right of its
  wave display (drag up or down, double-click for the default).
- New parameters (v0.11 version hint, appended): Filter Curve, LFO 1-3 Unipolar. Existing
  projects load, but their filter sounds different (brighter, longer sweeps, key tracking from C2):
  sound is frozen only from v1.0.
- Roadmap: hand-edited patterns move to v0.12, editable Perform graphs to v0.13.

## v0.10.0 (random phase and wave displays)

- **Rand** knob per oscillator (next to Phase): each note starts at Phase moved by a random amount,
  up to half a cycle either way at 100%. 0% = every note identical; in between = a controlled
  touch of analog life while RESET stays on. Dims with Phase when RESET is off.
- **Wave display** above each oscillator's knobs: one cycle of the wave from 0 degrees, an orange
  marker where every note starts, a shaded band over the range Rand spreads it, "FREE" when
  free-running and the voice count (x7) for unison and supersaw. The Wave menu moved up beside it,
  which also gives the other columns more room.
- Lab Health treats Rand as a choice: different note starts are not marked down when it is on.
- New parameters (v0.10 version hint, appended): Osc 1 / Osc 2 Phase Random (default 0%), so
  v0.9 projects sound the same.
- Roadmap: hand-edited patterns move to v0.11; v0.12 makes the Perform graphs editable (drag the
  filter peak for cutoff and resonance, drag the envelope corners for A/D/S/R).

## v0.9.0 (the phase pass, and the Lab's bottom line)

- **Every note can start the same way.** Each oscillator has a **RESET** switch (on by default)
  and a **Phase** knob: with RESET on, every note starts at that point of the wave, so attacks are
  identical (measured: bit-identical). 0 degrees is where the wave rises through zero, so a note
  starts from silence instead of with a step. RESET off = free-running, every note a little
  different, like analog. Unison voices start at fixed offsets from each other.
- **The sub is locked to Osc 1**: it starts at the same point of its own cycle, so the low end
  adds up the same way on every note.
- **Production no longer switches phase reset** (it was hidden: modern = reset). It still sets
  the analog drift. The RESET switches own phase now.
- **LFO RTRG and Phase**: each LFO can restart on every note (instead of following the bar),
  and its Phase knob sets where in the cycle it starts.
- **Low mono** (Master, default 120 Hz): everything below is mono (24 dB/oct on the side signal
  only). Wide unison no longer thins out or cancels in the low end. 0 = off.
- **Duck Nudge** (play strip): moves the duck up to 20 ms earlier or 40 ms later than the beat,
  to sit with a kick that is not exactly on the grid.
- **Less aliasing**: oscillators, noise and filter run at twice the sample rate, then a 39-tap
  half-band filter brings them back. A saw at 2.6 kHz through the ladder: -32 dB -> -42 dB
  (target -40). Costs about 40% more CPU per voice (16 voices of dual supersaw: ~18% -> ~25% of
  one core); a mono bass stays around 2%.
- **Fix found by the Lab**: the filter and mod envelopes started each new note where the previous
  note had left them, so the first note opened differently from the rest.
- **LAB: Health and Match scores** at the top of the Lab, each out of 100 with the reasons it is
  not 100 and the panel to look at.
  - Health = is anything broken: aliasing (25), clicks away from note starts (15), a stereo sub
    (15), note starts that differ when nothing should vary them (15), envelope timing (10),
    zipper noise (10), DC and overs (10). Taste is not judged: a fuzzy, squeaky patch can score
    100, and choices (free phase, drift, noise, accents, a bar-locked LFO) are left out, not marked
    down. The self-tests now run when the Lab opens and every 3 s, so Health follows the knobs.
  - Match = how close to the reference track: tone by octave (45), punch (20), low-end mono (15),
    width (20). Loudness is shown but not scored: one synth is never as loud as a mastered mix.
- New parameters (v0.9 version hint, appended): Osc 1/2 Phase Reset and Phase, LFO 1-3
  Retrigger and Phase, Low Mono, Duck Nudge. Existing projects load, but sound different where the
  new defaults apply (phase reset on, low mono at 120 Hz): sound is frozen only from v1.0.

## v0.8.0 (the Lab, Elementary Dev only)

- **LAB view** (third switch next to Perform and Synth, dev build only; the stable plugin does
  not contain it). One visual per measurement, measured live from the plugin's own output:
  - **Spectrum**: live, long-term average and a reference track, log frequency.
  - **Phase**: a phase scope (goniometer), correlation, and the share of the sub (below 150 Hz)
    that is stereo.
  - **Levels**: LUFS momentary, short-term and integrated (BS.1770), true peak (4x oversampled),
    crest factor (punch) and DC offset.
  - **Reference**: load a WAV or AIFF; its spectrum is drawn loudness-matched over yours, with a
    table (LUFS, crest, correlation, low-end side) and octave bands showing where you are louder
    or quieter.
  - **Note starts**: the first 30 ms of the last six notes overlaid, scaled to the same loudness,
    with how much their shapes differ.
  - **Envelope**: the last note's level over time with the knob times marked, and the measured
    attack and decay.
  - **Clicks & CPU**: clicks in the last 10 s (grey at note starts, orange elsewhere) and CPU load.
  - **Self-tests**: aliasing, decay and release timing, zipper noise and DC, rendered from the
    current patch.
- Every measurement was checked against signals with a known answer (a 0 dBFS sine reads 0 LUFS,
  opposite channels read -1, a between-samples peak is found, a 0.01 offset reads -40 dB, and so on).
- **Fix found by the Lab**: envelope stages that travel a short distance finished early (a 200 ms
  decay to 20% took 188 ms; a 300 ms release from 20% took 173 ms). They now take the time shown
  to within 0.2%.
- **Found, not fixed yet**: the saw aliases at -31 dB at 2.6 kHz (target -40 dB). Bass notes alias
  far less; this goes to the phase and oscillator pass (v0.9). The note-start overlay also shows
  attacks differing ~100% from note to note: the random start phases, also for v0.9.

## v0.7.0 (ARP: plain sequence and octaves)

- **ARP PLAIN**: your held notes in the order you played them, on every 16th, nothing added
  (one key = that note repeating). A fourth switch next to ARP A / B / C.
- **OCT 1 / 2 / 3**: every ARP pattern can climb 1, 2 or 3 octaves; after each pass through the
  notes it moves up an octave, then wraps back down.
- Hover over a pattern switch or the pattern display to see the pattern's name and what it plays.
- "ARP Plain" is appended to the Pattern menu and "ARP Octaves" is new (v0.7 version hint), so
  existing projects load unchanged.

## v0.6.0 (sound pass, from listening to v0.5)

- **Envelopes mean what they say.** Every stage now reaches its target at the time on its knob
  (before, a "200 ms" decay was 90% over in about 50 ms). Attack goes down to 0 ms: the peak on
  the first sample, the hard click of a punchy bass.
- **Punch retuned** for the real times: Punch 65 = a 1.5 ms attack and a ~110 ms pluck.
- **Filter envelope** now sweeps for as long as its Decay shows (measured: the brightness boost
  lasts ~120 ms instead of fading by 30 ms).
- **Trance gate**: attack down to 0, a curved release that drops fast, gaps that are really silent,
  half steps at about -8 dB (were -6 dB), and **64 steps**.
- **Delay rebuilt**: ping-pong (switchable), the lows cut going in so echoes never muddy the sub,
  repeats that darken and saturate like tape, and the dry signal always at full level.
- **Reverb rebuilt**: a plate-style network instead of JUCE's stock reverb. Lows and harsh highs cut
  going in, a smooth (not metallic) tail, and **Size in seconds** (0.4 to 8 s, measured within 5%).
- **Duck**: delay and reverb dip while the sound plays and bloom in the gaps (Delay row, 30%).
- Delay and reverb are now parallel sends from the dry signal.
- Sound changes on purpose: patches from earlier versions sound different (envelope times, attack
  range now 0 to 10 s, gate and effects). From v1.0 on, sound is frozen per the DAW rules.
- 34 new parameters with the v0.6 version hint (gate steps 33 to 64, Ping-pong, Duck).

## v0.5.0 (phase 5, the final look)

- **Hardware restyle** to the final design: a cream front panel divided by black rules, one
  embedded monospace face (JetBrains Mono, so it looks the same on every Mac), uppercase panel
  lettering, square switches with LEDs and pale green LCD displays for the sound's name, the
  tempo, the filter and envelope graphs and the pattern preview.
- **Knobs** are black hardware knobs with tick rings. A knob the Factors drive has a cap in that
  Factor's colour; a black cap means it is yours. The small square by its label is the link:
  filled = linked, empty = yours, press it to relink.
- **Factor bays** with long-throw faders and the value in a black tag.
- **Header**: element tabs with LEDs, Genre, and a tempo display that says where the tempo comes
  from (Cubase, host or internal). The preset row shows the sound's description and the
  Perform / Synth switch.
- **Trance gate** gets a playhead lane, step numbers, a 16 / 32 switch, sliders, and lights the
  preset the steps match.
- **Keys**: OCT - / OCT + with an octave readout, a pitch wheel (springs back, uses Bend range)
  and a mod wheel. The keyboard shows C1 to C5 with the playable keys in blue.
- **Mod wheel** (on screen or your controller's CC 1) opens the filter by up to 3 octaves.
- Sound is unchanged: a v0.4 project renders bit-identical. No parameter changes.

## v0.4.0 (phase 4, play strip)

- **Play strip** under both views: SEQ A / B / C with a live preview of the pattern, ARP A / B / C,
  Latch, note Length, Swing and Duck. Click the lit pattern again to switch it off.
- **Hand-made Bassline patterns**, three SEQ and three ARP per Genre: rolling Goa 16ths, melodic
  techno grooves with slides, trance offbeats. Hold a key and the pattern plays from that note;
  play a new key to move the line. ARP uses the chord you hold, or root, fifth and octave from one key.
- Locked to Cubase's 16th grid while it plays; when Cubase is stopped (or in the standalone app)
  the pattern starts on the key you press.
- **Latch** keeps the pattern going after you let go; the next key pressed after releasing
  everything starts a new one.
- **Trance gate** in the Synth view's MOD row: 16 or 32 steps (click: full, half, off), presets
  (Classic, Offbeat, Stutter, Dotted, Random), rate, depth, attack, release, swing and mix.
  It sits before the effects, so delay and reverb ring through the gaps.
- **Duck**: a tempo-synced dip on every beat, like sidechaining to the kick.
- **Tempo** in the standalone app: drag the BPM pill (double-click for 145). Cubase's tempo
  always wins when it is there.
- The LFOs move into compact rows next to the trance gate; the Synth view scrolls when needed
  (the window becomes resizable in v1.0).
- 46 new parameters with the v0.4 version hint, every one automatable. Projects from v0.3
  load and sound exactly as before.

## v0.3.0 (phase 3, Bassline Perform view)

- **Perform view.** Five Bassline Factors on coloured faders: Punch, Sub, Slide, Production, Mobile.
  Each drives several parameters at once; Genre (Goa / retro psy, Melodic techno, Trance) voices them.
- **Link / take over.** Every Factor-driven parameter has an automatable Link switch. Linked knobs follow
  the Factors with animation; drag one (or tap its link) to take it over, tap again or press Reattach all
  to hand it back. Automating a linked knob is ignored and shown as "automated, but linked".
- **Shape strip.** Cutoff, Resonance, Env amount and the amp ADSR, always in view. Ring colour shows the
  driving Factor; the caption says which ("from Punch + Production").
- **Live graphs.** Filter response (matching each filter type) and the amp envelope.
- **Synth view.** LFO row above the signal flow in four numbered columns: Oscillators, Filter, Envelopes,
  Effects. Coloured dots mark Factor-driven controls; tap a dot to relink or take over.
- **Osc 2 is now complete:** Unison, Detune and Width like Osc 1; Supersaw works on either.
  Unison is greyed out on Supersaw (always 7 voices).
- Production adds analog pitch drift (classic) or identical note attacks (modern); Punch and Sub
  loudness is compensated automatically.
- Header: element tabs (Bassline now; Acid, Lead and Pad later), Genre, tempo with its source.
  The Perform / Synth choice is saved with the project.
- Fix: values such as "412.111 Hz" now read "412 Hz" (in the plugin and in Cubase's automation lanes).
- 24 new parameters with the v0.3 version hint (Osc 2 unison/detune/width, element, genre,
  five Factors, 14 Link switches). Existing projects load unchanged.

## v0.2.1

- Fix: the computer keys keep playing notes while you turn knobs or use menus. Controls never
  take keyboard focus; in the standalone app the keyboard reclaims focus automatically. In Cubase
  focus is left alone so its shortcuts keep working.
- Z / X shift the computer keyboard's octave; the playable range is tinted on the piano.

## v0.2.0 (phase 2, engine)

- The real sound engine replaces the v0.1 placeholder voice:
  - Two band-limited oscillators (saw, square, triangle, sine, supersaw), Osc 1 unison up to 7 voices
    with detune and stereo width, sub oscillator, white or pink noise with high-pass.
  - Filters: 24 dB ladder, 18 dB diode-style, and state-variable low, band and high pass, with drive,
    key tracking and velocity accent.
  - Analog-style exponential envelopes for amp, filter and modulation.
  - Poly (up to 16 voices), mono and legato modes, glide, pitch bend range, sustain pedal.
  - Three tempo-synced LFOs locked to Cubase's beat position (cutoff, pitch, osc mix, width, volume).
  - Effects: drive (tube, tape, fold), Mobile harmonics, chorus, tempo-synced delay, reverb with
    pre-delay, three-band EQ.
- Dev panel: the full synth as colour-coded rows, every control attached to a host parameter.
- 64 new parameters, all with the v0.2 version hint; menus are defined once in `core/Choices.h`.
- Works in 256-sample chunks internally, so it behaves the same at every host buffer size.

## v0.1.0 (phase 1, foundation)

- New project, independent of SaarSynth.
- Stable (`Elementary`) and dev (`Elementary Dev`) plugins that install side by side.
- Frozen parameter ID registry and versioned, migratable project state.
- First parameters: master gain and the Shape strip's filter and amp envelope.
- Placeholder voice (saw, low-pass, envelope) so the plugin plays in Cubase.
- DAW compatibility rules and code standards.
