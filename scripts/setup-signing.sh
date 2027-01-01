#!/usr/bin/env bash
# Sets up signing and notarization with your Apple Developer account, once per Mac. After it,
# scripts/make-installer.sh (and publish-release.sh) sign and notarize by themselves.
#
#   scripts/setup-signing.sh request                 1. a key and a certificate request
#   (browser) developer.apple.com > Certificates > +: "Developer ID Application", upload
#             ~/.elementary-signing/elementary.certSigningRequest, download; then the same
#             for "Developer ID Installer" (the same request file)
#   scripts/setup-signing.sh import <app.cer> <installer.cer>   2. into your login keychain
#   (browser) account.apple.com > Sign-In and Security > App-Specific Passwords: make one
#   scripts/setup-signing.sh notary                  3. stores the notary login in the keychain
#   scripts/setup-signing.sh check                   what is set up
#
# Nothing here goes into the repo: the key and the request live in ~/.elementary-signing until
# the import, which moves the key into the keychain and deletes the files.
set -euo pipefail

dir="$HOME/.elementary-signing"
key="$dir/elementary.key"
csr="$dir/elementary.certSigningRequest"
keychain="$HOME/Library/Keychains/login.keychain-db"
profile="elementary-notary"

identities() { security find-identity -v 2>/dev/null | grep '"Developer ID' || true; }

case "${1:-}" in
request)
    mkdir -p "$dir"
    chmod 700 "$dir"
    if [[ -f "$key" ]]; then
        echo "A request is already waiting: $csr (delete $dir to start over)."
    else
        # macOS's own openssl (LibreSSL), whatever else is on the PATH.
        /usr/bin/openssl req -new -newkey rsa:2048 -nodes -keyout "$dir/request.key" -out "$csr" \
            -subj "/CN=Elementary signing/C=IL" 2>/dev/null
        /usr/bin/openssl rsa -in "$dir/request.key" -out "$key" 2>/dev/null # PKCS#1, for security import
        rm -f "$dir/request.key"
        chmod 600 "$key"
        echo "Made the request: $csr"
    fi
    echo
    echo "Next, in the browser: https://developer.apple.com/account/resources/certificates/add"
    echo "  Developer ID Application (G2 Sub-CA) > upload that file > Download"
    echo "  then again: Developer ID Installer (G2 Sub-CA) > the same file > Download"
    echo "Then: scripts/setup-signing.sh import ~/Downloads/developerID_application.cer ~/Downloads/developerID_installer.cer"
    ;;
import)
    [[ $# -eq 3 ]] || { echo "Usage: $0 import <application.cer> <installer.cer>" >&2; exit 1; }
    [[ -f "$key" ]] || { echo "No key in $dir: run '$0 request' first." >&2; exit 1; }
    # Apple's Developer ID intermediate certificate, which every signature chains through.
    intermediate="$dir/DeveloperIDG2CA.cer"
    curl -fsSL -o "$intermediate" https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer
    security import "$intermediate" -k "$keychain" >/dev/null 2>&1 || true
    # The key, usable by codesign and productsign (macOS may still ask once: Always Allow).
    security import "$key" -k "$keychain" -t priv -f openssl \
        -T /usr/bin/codesign -T /usr/bin/productsign -T /usr/bin/productbuild
    for cer in "$2" "$3"; do
        security import "$cer" -k "$keychain"
    done
    rm -P "$key" 2>/dev/null || rm -f "$key"
    rm -f "$csr" "$intermediate"
    echo
    "$0" check
    ;;
notary)
    team="$(identities | sed -n 's/.*Developer ID Application: .*(\([A-Z0-9]*\))".*/\1/p' | head -n 1)"
    [[ -n "$team" ]] || { echo "Import the certificates first ($0 import ...)." >&2; exit 1; }
    read -r -p "Your Apple ID (email): " appleId
    echo "Team ID: $team. Now paste the app-specific password when asked (it isn't shown)."
    xcrun notarytool store-credentials "$profile" --apple-id "$appleId" --team-id "$team"
    echo
    "$0" check
    ;;
check)
    echo "Signing identities:"
    found="$(identities)"
    if [[ -n "$found" ]]; then printf '%s\n' "$found"; else echo "   none"; fi
    app=0 pkg=0
    grep -q '"Developer ID Application' <<<"$found" && app=1
    grep -q '"Developer ID Installer' <<<"$found" && pkg=1
    if xcrun notarytool history --keychain-profile "$profile" >/dev/null 2>&1; then
        echo "Notary login: stored ($profile)"
        notary=1
    else
        echo "Notary login: not stored"
        notary=0
    fi
    echo
    if [[ "$app$pkg$notary" == 111 ]]; then
        echo "Ready: make-installer.sh will sign and notarize."
    else
        [[ "$app" == 1 ]] || echo "Missing: Developer ID Application certificate"
        [[ "$pkg" == 1 ]] || echo "Missing: Developer ID Installer certificate"
        [[ "$notary" == 1 ]] || echo "Missing: notary login ($0 notary)"
    fi
    ;;
*)
    sed -n '2,16p' "$0"
    exit 1
    ;;
esac
