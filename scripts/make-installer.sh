#!/usr/bin/env bash
# Builds the installer to send to friends: one universal macOS package (Apple Silicon and
# Intel, macOS 11 or newer) with Elementary as a VST3 and as a standalone app.
#
#   scripts/make-installer.sh           -> dist/Elementary-<version>-mac.pkg
#   scripts/make-installer.sh --clean   start the installer build from scratch
#
# The package is not signed by Apple (no Developer ID yet), so macOS asks each friend to
# allow it once: dist/HOW-TO-INSTALL.txt says how. Send both files.
#
# It builds the stable Elementary (no Lab, no DEV tag) in build-installer/, apart from your
# day-to-day build, and installs nothing on this Mac.
set -euo pipefail
cd "$(dirname "$0")/.."

clean=0
for arg in "$@"; do
    case "$arg" in
        --clean) clean=1 ;;
        -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
        *) echo "Unknown option: $arg (try --help)" >&2; exit 1 ;;
    esac
done

for tool in cmake pkgbuild productbuild codesign lipo plutil; do
    command -v "$tool" >/dev/null || { echo "Missing $tool (Xcode command-line tools, cmake)" >&2; exit 1; }
done

build="build-installer"
dist=dist
stage="$build/stage"
version="$(sed -n 's/^project(Elementary VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
label="$(git describe --tags --exact-match 2>/dev/null || git describe --tags 2>/dev/null || echo "v$version")"
label="${label#v}"
[[ -n "$version" ]] || { echo "Could not read the version from CMakeLists.txt" >&2; exit 1; }

[[ "$clean" == 1 ]] && rm -rf "$build"
jobs="$(sysctl -n hw.ncpu)"

echo "== Building Elementary $label (universal: arm64 + x86_64)"
cmake -B "$build" -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" \
    -DELEMENTARY_BUILD_DEV=OFF \
    -DELEMENTARY_COPY_AFTER_BUILD=OFF
cmake --build "$build" --config Release --target Elementary_VST3 Elementary_Standalone -j"$jobs"

artefacts="$build/Elementary_artefacts/Release"
vst3="$artefacts/VST3/Elementary.vst3"
app="$artefacts/Standalone/Elementary.app"
[[ -d "$vst3" && -d "$app" ]] || { echo "Build output missing under $artefacts" >&2; exit 1; }

echo "== Checking both architectures are inside"
for binary in "$vst3/Contents/MacOS/Elementary" "$app/Contents/MacOS/Elementary"; do
    archs="$(lipo -archs "$binary")"
    [[ "$archs" == *arm64* && "$archs" == *x86_64* ]] || { echo "$binary is only: $archs" >&2; exit 1; }
    echo "   $(basename "$(dirname "$(dirname "$(dirname "$binary")")")"): $archs"
done

echo "== Signing ad hoc (Apple Silicon needs a signature; this is not an Apple Developer ID)"
rm -rf "$stage"
mkdir -p "$stage/vst3" "$stage/app" "$stage/packages"
cp -R "$vst3" "$stage/vst3/"
cp -R "$app" "$stage/app/"
codesign --force --deep --sign - "$stage/vst3/Elementary.vst3"
codesign --force --deep --sign - "$stage/app/Elementary.app"

# A component package per part. Not relocatable: the installer must put them exactly where
# they belong, not "update" a copy it finds elsewhere on the disk.
component() { # name root install-location identifier
    local plist="$build/$1.plist"
    pkgbuild --analyze --root "$2" "$plist" >/dev/null
    local i=0
    while plutil -extract "$i" xml1 -o /dev/null "$plist" 2>/dev/null; do
        plutil -replace "$i.BundleIsRelocatable" -bool NO "$plist"
        i=$((i + 1))
    done
    pkgbuild --root "$2" --component-plist "$plist" --install-location "$3" \
        --identifier "$4" --version "$version" "$stage/packages/$1.pkg" >/dev/null
}
echo "== Packaging"
component Elementary-VST3 "$stage/vst3" /Library/Audio/Plug-Ins/VST3 com.saarubio.elementary.pkg.vst3
component Elementary-App "$stage/app" /Applications com.saarubio.elementary.pkg.app

sed -e "s/@VERSION@/$version/g" -e "s/@LABEL@/$label/g" installer/distribution.xml > "$build/distribution.xml"
mkdir -p "$build/resources"
for page in welcome conclusion; do
    sed "s/@LABEL@/$label/g" "installer/resources/$page.html" > "$build/resources/$page.html"
done

mkdir -p "$dist"
out="$dist/Elementary-$label-mac.pkg"
rm -f "$out"
productbuild --distribution "$build/distribution.xml" --resources "$build/resources" \
    --package-path "$stage/packages" "$out"
sed "s/@LABEL@/$label/g" installer/HOW-TO-INSTALL.txt > "$dist/HOW-TO-INSTALL.txt"

echo
echo "Done:"
ls -lh "$out" "$dist/HOW-TO-INSTALL.txt"
echo "Send both files. Check it first on this Mac: double-click the .pkg (it shows what it installs)."
