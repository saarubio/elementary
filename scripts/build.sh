#!/usr/bin/env bash
# Builds Elementary and installs it where Cubase looks:
#   VST3 -> ~/Library/Audio/Plug-Ins/VST3
#   AU   -> ~/Library/Audio/Plug-Ins/Components
#
# Usage:
#   scripts/build.sh            build Elementary Dev (day-to-day work)
#   scripts/build.sh stable     build Elementary (the one used in real tracks)
#   scripts/build.sh all        build both
#   add --clean to start from scratch, --debug for a debug build
set -euo pipefail
cd "$(dirname "$0")/.."

flavour="dev"
config="Release"
clean=0

for arg in "$@"; do
    case "$arg" in
        dev|stable|all) flavour="$arg" ;;
        --clean) clean=1 ;;
        --debug) config="Debug" ;;
        -h|--help) sed -n '2,11p' "$0"; exit 0 ;;
        *) echo "Unknown option: $arg (try --help)" >&2; exit 1 ;;
    esac
done

case "$flavour" in
    dev) targets=(ElementaryDev_All) ;;
    stable) targets=(Elementary_All) ;;
    all) targets=(ElementaryDev_All Elementary_All) ;;
esac

if [[ "$clean" == 1 ]]; then
    rm -rf build
fi

jobs="$(sysctl -n hw.ncpu 2>/dev/null || nproc)"

cmake -B build -DCMAKE_BUILD_TYPE="$config"
for target in "${targets[@]}"; do
    cmake --build build --config "$config" --target "$target" -j"$jobs"
done

echo
echo "Installed:"
ls -1d ~/Library/Audio/Plug-Ins/VST3/Elementary*.vst3 2>/dev/null || true
echo
echo "In Cubase: Studio > VST Plug-in Manager > Rescan."
