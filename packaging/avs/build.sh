#!/usr/bin/env bash
# Build the AVS engine and collect its presets next to a Winamp build.
#
# Usage: packaging/avs/build.sh [build folder] [more options for CMake]
# Builds for the machine it runs on: x86_64 and arm64 are tested. Needs a C++
# compiler, CMake, Ninja, git, Python 3, and NASM on x86_64. To cross-compile,
# set CC and CXX and pass -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$(realpath "${1:-build}")
shift $(( $# > 0 ))
src="$out/_deps/vis_avs"
simde="$out/_deps/simde"
fetch() { # folder, repository, revision
    if [[ ! -d "$1/.git" ]]; then
        git clone --filter=blob:none --no-checkout "$2" "$1"
    fi
    git -C "$1" checkout --quiet --force --detach "$3"
}
fetch "$src" https://github.com/grandchild/vis_avs.git 1cee1f3d4f783b830538c3e4d2082a2c59521dee
# Version 0.8.2. Its headers turn the engine's SSE intrinsics into NEON on ARM.
fetch "$simde" https://github.com/simd-everywhere/simde.git 71fd833d9666141edcd1d3c109a80e228303d8d7
# Makes the engine build for any 64-bit CPU and draw the same on each, and fixes
# crashes. On x86 the baseline is SSE4.1 (any PC since about 2011), where upstream
# tunes for the machine that compiles it.
git -C "$src" clean --quiet --force -d avs
git -C "$src" apply "$root/packaging/avs/vis_avs.patch"
cmake -S "$src" -B "$src/build" -G Ninja -DSIMDE_DIR="$simde" \
      -DNO_PIPEWIRE=ON -DNO_FFMPEG=ON -DCMAKE_BUILD_TYPE=Release "$@"
targets=(avs_eel avs_common)
# The script engine's machine code templates for x86_64 are a separate library.
if [[ -d "$src/build/CMakeFiles/avs_eel_asm.dir" ]]; then
    targets+=(avs_eel_asm)
fi
cmake --build "$src/build" --target "${targets[@]}" -j "${JOBS:-$(nproc)}"

dest="$out/avs"
rm -rf "$dest"
mkdir -p "$dest/presets"
# One static program, so it runs whatever libraries are installed.
mapfile -t objects < <(find "$src/build/CMakeFiles" -path '*/avs_*.dir/*' -name '*.o')
"${CXX:-g++}" -O2 -std=c++17 -fsigned-char -static -s -Wl,-z,noexecstack -I"$src/avs/vis_avs" \
    "$root/src/avs_helper.cpp" "${objects[@]}" -lpthread -o "$dest/winamp-avs"
# The presets come with the AVS source and share its license.
cp "$src/LICENSE.TXT" "$dest/"
printf '\n\nSIMDe (https://github.com/simd-everywhere/simde)\n\n' >> "$dest/LICENSE.TXT"
cat "$simde/COPYING" >> "$dest/LICENSE.TXT"
cp "$src/avs/vis_avs/presets/"*.avs "$dest/presets/"
# Draws only with the FyrewurX plug-in, which was never open source.
rm "$dest/presets/justin - fireworks kaliadascope mk 2.avs"
# Our own presets, in a folder that the preset list shows as a group.
python3 -B "$root/packaging/avs/make_presets.py" "$dest/steventechno"
echo "AVS engine and $(find "$dest" -name '*.avs' | wc -l) presets are in $dest"
