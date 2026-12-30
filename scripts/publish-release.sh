#!/usr/bin/env bash
# Publishes the tagged version: the installer as a GitHub release and the web page.
#
#   scripts/publish-release.sh               build the installer, then publish
#   scripts/publish-release.sh --skip-build  publish the installer already in dist/
#
# Run it on main with the version's tag on the last commit (the tag names the release).
# It pushes main and the tags, creates the release "Elementary <version>" with the .pkg and
# HOW-TO-INSTALL.txt (its notes: the version's CHANGELOG section; an -rc is marked as a
# test version), and puts site/ on the gh-pages branch. The page finds the newest release
# by itself, so the page only changes when site/ does.
set -euo pipefail
cd "$(dirname "$0")/.."

build=1
for arg in "$@"; do
    case "$arg" in
        --skip-build) build=0 ;;
        -h|--help) sed -n '2,11p' "$0"; exit 0 ;;
        *) echo "Unknown option: $arg (try --help)" >&2; exit 1 ;;
    esac
done

command -v gh >/dev/null || { echo "Needs the GitHub CLI: brew install gh, then gh auth login" >&2; exit 1; }
gh auth status >/dev/null 2>&1 || { echo "gh is not logged in: gh auth login" >&2; exit 1; }

[[ "$(git rev-parse --abbrev-ref HEAD)" == main ]] || { echo "Switch to main first." >&2; exit 1; }
[[ -z "$(git status --porcelain)" ]] || { echo "Commit or stash your changes first." >&2; exit 1; }
tag="$(git describe --tags --exact-match 2>/dev/null)" ||
    { echo "The last commit has no version tag (git describe --tags --exact-match)." >&2; exit 1; }
label="${tag#v}"

repo="$(gh repo view --json nameWithOwner -q .nameWithOwner)"
visibility="$(gh repo view --json visibility -q .visibility)"
if [[ "$visibility" != PUBLIC ]]; then
    echo "$repo is $visibility: friends can't download from a private repo." >&2
    echo "Make it public first: gh repo edit $repo --visibility public --accept-visibility-change-consequences" >&2
    exit 1
fi

pkg="dist/Elementary-$label-mac.pkg"
if [[ "$build" == 1 ]]; then
    scripts/make-installer.sh
fi
[[ -f "$pkg" && -f dist/HOW-TO-INSTALL.txt ]] || { echo "Missing $pkg (run without --skip-build)" >&2; exit 1; }

# The release notes: this version's CHANGELOG section, without its title line.
notes="$(mktemp)"
trap 'rm -f "$notes"' EXIT
awk -v head="## $tag " '
    index($0, head) == 1 { on = 1; next }
    on && /^## v/ { exit }
    on { print }
' CHANGELOG.md > "$notes"
[[ -s "$notes" ]] || echo "Elementary $label." > "$notes"

echo "== Pushing main and the tags to $repo"
git push origin main --tags

echo "== Release $tag"
flags=()
[[ "$label" == *-* ]] && flags+=(--prerelease)
if gh release view "$tag" --repo "$repo" >/dev/null 2>&1; then
    gh release upload "$tag" "$pkg" dist/HOW-TO-INSTALL.txt --repo "$repo" --clobber
    gh release edit "$tag" --repo "$repo" --notes-file "$notes" ${flags[@]+"${flags[@]}"}
else
    gh release create "$tag" "$pkg" dist/HOW-TO-INSTALL.txt --repo "$repo" \
        --title "Elementary $label" --notes-file "$notes" --verify-tag ${flags[@]+"${flags[@]}"}
fi

echo "== The page (site/ -> gh-pages)"
page="$(git commit-tree "$(git rev-parse HEAD:site)" -m "Page for $tag")"
git push --force origin "$page:refs/heads/gh-pages"
if ! gh api "repos/$repo/pages" >/dev/null 2>&1; then
    gh api -X POST "repos/$repo/pages" -f "source[branch]=gh-pages" -f "source[path]=/" >/dev/null
    echo "   GitHub Pages turned on (the first build takes a minute or two)."
fi

owner="${repo%%/*}"
name="${repo#*/}"
echo
echo "Published $tag:"
echo "   Page:     https://$(echo "$owner" | tr '[:upper:]' '[:lower:]').github.io/$name/"
echo "   Release:  https://github.com/$repo/releases/tag/$tag"
