# Changelog

All notable changes, newest first. Versions follow SemVer.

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
