# Elementary

A synth built around musical roles instead of presets. Pick an element
(Bassline, Acid, Lead, Pad), shape it with five high-level Factors, and open
the full synth only when you want to.

Status: **v1.2 release candidate** (Bassline and Acid, each with its five Factors and patterns;
modulation everywhere with a scope; your own presets; Lead and Pad follow from v1.3). Five Bassline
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

## Installer (to share)

```bash
scripts/make-installer.sh   # -> dist/Elementary-<version>-mac.pkg + dist/HOW-TO-INSTALL.txt
```

One universal package (Apple Silicon and Intel, macOS 11+): the stable Elementary as a VST3
(/Library/Audio/Plug-Ins/VST3) and the standalone app (/Applications). It builds in
`build-installer/` and installs nothing on this Mac. Signed and notarized when
`scripts/setup-signing.sh` has been run once on this Mac; otherwise HOW-TO-INSTALL.txt tells
friends how to allow it.

## DSP checks (optional)

```bash
cmake -S . -B build-review -DELEMENTARY_BUILD_DSP_TESTS=ON -DELEMENTARY_COPY_AFTER_BUILD=OFF
cmake --build build-review --target ElementaryDspTests && ctest --test-dir build-review
```

## Publishing a version

Tag the version on main, then:

```bash
scripts/publish-release.sh   # builds the installer, pushes, creates the GitHub release, updates the page
```

The page (`site/`, on Cloudflare Pages when `git config elementary.cloudflareAccount` names the
account, else GitHub Pages from the `gh-pages` branch; see the script's header) reads the newest release
from GitHub, so its download button and "What's new" follow each release by themselves. The
screenshots in `site/img` are the stable plugin at 2x.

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

## License

Elementary is open source under the [GNU AGPL v3](LICENSE), the licence JUCE is free under.
Copyright (C) 2026 Saar. The JetBrains Mono fonts are under the SIL Open Font License
(resources/fonts/OFL.txt).
