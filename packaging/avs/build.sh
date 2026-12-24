#!/usr/bin/env bash
# Build the AVS engine and collect its presets next to a Winamp build.
#
# Usage: packaging/avs/build.sh [build folder]
# Needs a compiler for 32-bit x86, CMake, Ninja, git, and the static 32-bit
# libuuid. On Ubuntu: g++-multilib uuid-dev:i386.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$(realpath "${1:-build}")
src="$out/_deps/vis_avs"
rev=1cee1f3d4f783b830538c3e4d2082a2c59521dee
if [[ ! -d "$src/.git" ]]; then
    git clone https://github.com/grandchild/vis_avs.git "$src"
fi
git -C "$src" checkout --quiet --force --detach "$rev"
# Fixes for crashes, and a baseline of SSE4.1 (any PC since about 2011) where
# upstream tunes for the machine that compiles it.
git -C "$src" apply "$root/packaging/avs/vis_avs.patch"
toolchain="$src/CMake-Linux32cross-toolchain.txt"
if [[ -f /usr/lib/i386-linux-gnu/pkgconfig/uuid.pc ]]; then
    sed 's@/usr/lib32@/usr/lib/i386-linux-gnu@' "$toolchain" > "$src/ubuntu.cmake"
    toolchain="$src/ubuntu.cmake"
fi
cmake -S "$src" -B "$src/build32" -G Ninja --toolchain "$toolchain" \
      -DNO_PIPEWIRE=ON -DNO_FFMPEG=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$src/build32" --target avs_eel avs_common -j "${JOBS:-$(nproc)}"

dest="$out/avs"
rm -rf "$dest"
mkdir -p "$dest/presets"
# One static program, so it also runs where no 32-bit libraries are installed.
mapfile -t objects < <(find "$src/build32/CMakeFiles/avs_eel.dir" "$src/build32/CMakeFiles/avs_common.dir" -name '*.o')
g++ -m32 -march=core2 -msse4.1 -mtune=generic -O2 -std=c++17 -static -I"$src/avs/vis_avs" "$root/src/avs_helper.cpp" \
    "${objects[@]}" -luuid -lpthread -o "$dest/winamp-avs"
strip "$dest/winamp-avs"
# The presets come with the AVS source and share its license.
cp "$src/LICENSE.TXT" "$dest/"
cp "$src/avs/vis_avs/presets/"*.avs "$dest/presets/"
# Draws only with the FyrewurX plug-in, which was never open source.
rm "$dest/presets/justin - fireworks kaliadascope mk 2.avs"
# Our own presets, in a folder that the preset list shows as a group.
python3 -B "$root/packaging/avs/make_presets.py" "$dest/steventechno"
echo "AVS engine and $(find "$dest" -name '*.avs' | wc -l) presets are in $dest"
