# Code standards

## Language and layout

- C++20, JUCE 8, CMake. No compiler extensions.
- Formatting is defined by `.clang-format` (Allman braces, 4 spaces, 110 columns).
  Run `clang-format -i` on changed files before committing.
- Everything lives in `namespace elementary` (sub-namespaces: `ids`, `state`, `dsp`).
- Source tree:
  - `source/core`: parameters, state, shared logic with no audio or UI code.
  - `source/dsp`: audio code. No JUCE GUI includes.
  - `source/plugin`: the processor and editor that tie it together.

## Naming

- Types: `PascalCase`. Functions and variables: `camelCase`. Constants: `camelCase`
  with `constexpr`.
- Names say what something is in plain words: `releaseMs`, not `rel` or `r`.
- Units in names when a value has one: `cutoffHz`, `attackMs`, `gainDb`.

## Rules

- No raw `new`/`delete` except where JUCE takes ownership (`addVoice`, `createEditor`).
- `const` wherever possible; classes are `final` unless designed for inheritance.
- Real-time safety rules in `docs/DAW_COMPATIBILITY.md` are mandatory for any code
  reachable from `processBlock`.
- Zero compiler warnings with JUCE's recommended warning flags.
- Comments explain *why*, not what. Every file that is a placeholder says so at the top.

## Git

- `main` is always buildable. Work happens on short branches named
  `phase-N/short-topic` and merges when the phase's check passes.
- Commit messages follow Conventional Commits: `feat:`, `fix:`, `refactor:`,
  `docs:`, `build:`, `chore:`. One logical change per commit.
- Versions follow SemVer and are tagged `vX.Y.Z` on `main`. The version lives
  only in the top-level `CMakeLists.txt`.
- `CHANGELOG.md` gets an entry for every tagged version.
