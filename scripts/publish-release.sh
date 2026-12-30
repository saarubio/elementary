#!/usr/bin/env bash
# Publishes the tagged version: the installer as a GitHub release and the web page.
#
#   scripts/publish-release.sh               build the installer, then publish
#   scripts/publish-release.sh --skip-build  publish the installer already in dist/
#
# Run it on main with the version's tag on the last commit (the tag names the release).
# It pushes main and the tag, builds the installer, creates the release "Elementary <version>"
# with the .pkg and HOW-TO-INSTALL.txt (its notes: the version's CHANGELOG section; an -rc is
# marked as a test version), then publishes site/ (Cloudflare Pages, or GitHub Pages). The page
# finds the newest release by itself, so the page only changes when site/ does.
#
# The page on Cloudflare Pages (your own account), once:
#   npx wrangler login            (log in with YOUR account in the browser)
#   npx wrangler whoami           (lists the accounts you can reach and their IDs)
#   git config elementary.cloudflareAccount <your account ID>
# The account ID stays in this clone's .git/config (never committed); every deploy is pinned
# to it. Optional: git config elementary.cloudflareProject <name> (default elementary-synth).
set -euo pipefail
cd "$(dirname "$0")/.."

build=1
for arg in "$@"; do
    case "$arg" in
        --skip-build) build=0 ;;
        -h|--help) sed -n '2,19p' "$0"; exit 0 ;;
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

owner="${repo%%/*}"
name="${repo#*/}"
pageUrl="https://$(echo "$owner" | tr '[:upper:]' '[:lower:]').github.io/$name/"

# 1. The code: main and this version's tag (only this tag, so old tags can't block it).
echo "== 1/4 Pushing main and $tag to $repo"
if ! git push origin main "refs/tags/$tag"; then
    echo "The push failed. If it asked for a password: gh auth setup-git, then run this again." >&2
    exit 1
fi

# 2. The installer.
pkg="dist/Elementary-$label-mac.pkg"
echo "== 2/4 The installer"
if [[ "$build" == 1 ]]; then
    scripts/make-installer.sh
fi
[[ -f "$pkg" && -f dist/HOW-TO-INSTALL.txt ]] || { echo "Missing $pkg (run without --skip-build)" >&2; exit 1; }

# 3. The release, with this version's CHANGELOG section (without its title line) as notes.
notes="$(mktemp)"
trap 'rm -f "$notes"' EXIT
awk -v head="## $tag " '
    index($0, head) == 1 { on = 1; next }
    on && /^## v/ { exit }
    on { print }
' CHANGELOG.md > "$notes"
[[ -s "$notes" ]] || echo "Elementary $label." > "$notes"

echo "== 3/4 Release $tag"
flags=()
[[ "$label" == *-* ]] && flags+=(--prerelease)
if gh release view "$tag" --repo "$repo" >/dev/null 2>&1; then
    gh release upload "$tag" "$pkg" dist/HOW-TO-INSTALL.txt --repo "$repo" --clobber
    gh release edit "$tag" --repo "$repo" --notes-file "$notes" ${flags[@]+"${flags[@]}"}
else
    gh release create "$tag" "$pkg" dist/HOW-TO-INSTALL.txt --repo "$repo" \
        --title "Elementary $label" --notes-file "$notes" --verify-tag ${flags[@]+"${flags[@]}"}
fi

# 4. The page last, so it never offers a version whose release isn't up yet.
# The page goes to Cloudflare Pages when this repo names your Cloudflare account (see the top),
# else to GitHub Pages.
cfAccount="$(git config --get elementary.cloudflareAccount || true)"
cfProject="$(git config --get elementary.cloudflareProject || echo elementary-synth)"
if [[ -n "$cfAccount" ]]; then
    echo "== 4/4 The page (site/ -> Cloudflare Pages, project $cfProject)"
    command -v npx >/dev/null || { echo "Needs Node for wrangler: brew install node" >&2; exit 1; }
    export CLOUDFLARE_ACCOUNT_ID="$cfAccount" # only ever this account, whatever else you can reach
    projects="$(npx --yes wrangler pages project list 2>/dev/null || true)"
    if ! grep -qw -- "$cfProject" <<<"$projects"; then
        npx --yes wrangler pages project create "$cfProject" --production-branch main
    fi
    npx --yes wrangler pages deploy site --project-name "$cfProject" --branch main \
        --commit-hash "$(git rev-parse HEAD)" --commit-message "$tag" --commit-dirty=true
    pageUrl="https://$cfProject.pages.dev/ (if the name was free; wrangler printed the address above)"
else
    echo "== 4/4 The page (site/ -> gh-pages)"
    page="$(git commit-tree "$(git rev-parse HEAD:site)" -m "Page for $tag")"
    git push --force origin "$page:refs/heads/gh-pages"
    if ! gh api "repos/$repo/pages" >/dev/null 2>&1; then
        gh api -X POST "repos/$repo/pages" -f "source[branch]=gh-pages" -f "source[path]=/" >/dev/null
        echo "   GitHub Pages turned on: $pageUrl (the first build takes a minute or two)."
    fi
fi

echo
echo "Published $tag:"
echo "   Page:     $pageUrl"
echo "   Release:  https://github.com/$repo/releases/tag/$tag"
