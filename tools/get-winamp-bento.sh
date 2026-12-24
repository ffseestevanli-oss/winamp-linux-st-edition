#!/usr/bin/env bash
# Install Winamp's own Bento and Big Bento skins from a Winamp 5.5+ installer.
# They belong to Winamp, so this player cannot ship them. Needs 7z (p7zip).
#
# Usage: tools/get-winamp-bento.sh winamp-installer.exe [skins folder]
set -euo pipefail

installer="${1:?Usage: $0 winamp-installer.exe [skins folder]}"
target="${2:-$HOME/.winamp/skins}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# The installer is only unpacked here, never run.
7z x -y -o"$work" "$installer" '*/Bento/*' '*/Big Bento/*' >/dev/null
mkdir -p "$target"
for name in "Bento" "Big Bento"; do
    found="$(find "$work" -type f -path "*/$name/skin.xml" -print -quit)"
    if [[ -z "$found" ]]; then
        echo "\"$name\" is not in this installer." >&2
        exit 1
    fi
    if [[ -e "$target/$name" ]]; then
        echo "\"$name\" is already in $target, left as it is."
        continue
    fi
    cp -r "$(dirname "$found")" "$target/$name"
    echo "Installed \"$name\"."
done
echo "Open Preferences > Skins > Modern Skins and double-click it."
