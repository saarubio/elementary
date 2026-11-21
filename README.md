# Elementary

A synth built around musical roles instead of presets. Pick an element
(Bassline, Acid, Lead, Pad), shape it with five high-level Factors, and open
the full synth only when you want to.

Status: **v0.1, foundation**. Plays a placeholder sound with the real parameter
set, so it can be tested in Cubase. The engine arrives in v0.2, the Bassline
Factors in v0.3.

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
# elementary
