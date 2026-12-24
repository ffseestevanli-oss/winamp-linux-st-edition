#!/usr/bin/env bash
# Install the AVS presets of a Winamp 5 installer for this player to use.
# Their authors keep the rights, so this player cannot ship them. Needs 7z (p7zip).
#
# Usage: tools/get-winamp-avs.sh winamp-installer.exe [presets folder]
set -euo pipefail

installer="${1:?Usage: $0 winamp-installer.exe [presets folder]}"
target="${2:-$HOME/.winamp/avs}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# The installer is only unpacked here, never run.
7z x -y -o"$work" "$installer" 'Plugins/avs/*' >/dev/null
if [[ -z "$(find "$work" -name '*.avs' -print -quit)" ]]; then
    echo "There are no AVS presets in this installer." >&2
    exit 1
fi
mkdir -p "$target"
# The plug-ins (.ape) are Windows programs, and the player has its own versions.
find "$work" -name '*.ape' -delete
cp -r "$work/Plugins/avs/." "$target/"
echo "Installed $(find "$target" -name '*.avs' | wc -l) presets in $target."
echo "Start the player again to see them under Presets in the visualizer."
