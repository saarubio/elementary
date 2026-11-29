# Elementary

A synth built around musical roles instead of presets. Pick an element
(Bassline, Acid, Lead, Pad), shape it with five high-level Factors, and open
the full synth only when you want to.

Status: **v1.1.0 release candidate** (modulation everywhere: up to four LFOs and envelopes,
eight connections to any knob; on top of v1.0's finished Bassline, resizable window and your own
presets; Acid, Lead and Pad follow from v1.2). Five Bassline
Factors drive the Shape knobs and more; the Synth view shows the whole synth as a signal flow with a trance gate;
the play strip plays hand-made SEQ and ARP patterns from the key you hold.

## Build (macOS)

Requires Xcode command-line tools and CMake (`brew install cmake`).

```bash
scripts/build.sh            # Elementary Dev
scripts/build.sh stable     # Elementary
scripts/build.sh all        # both
```

The first build downloads JUCE into `.deps/`. Plugins install to
`~/Library/Audio/Plug-Ins/`; in Cubase use Studio > VST Plug-in Manager > Rescan.

## Two flavours

| Plugin | Use | Plugin code |
| --- | --- | --- |
| Elementary | Real tracks. Only updated on a tagged release | `Elm1` |
| Elementary Dev | Day-to-day development. Safe to break | `ElmD` |

Both install side by side, so experiments never touch your projects.

## Docs

- [DAW compatibility rules](docs/DAW_COMPATIBILITY.md)
- [Code standards](docs/CODE_STANDARDS.md)
- [Changelog](CHANGELOG.md)
