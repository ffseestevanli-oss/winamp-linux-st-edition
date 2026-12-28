#!/usr/bin/env bash
# Build the Winamp AppImage. Build on an old glibc (the release
# workflow uses Ubuntu 22.04) so the result runs on newer distributions.
# Qt 6.8+, its FFmpeg media backend, TagLib, and projectM are bundled.
# QMAKE selects the Qt to bundle, for example ~/Qt/6.9.3/gcc_64/bin/qmake6.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-"$ROOT/build-appimage"}"
APPDIR="$BUILD_DIR/AppDir"
TOOLS="$BUILD_DIR/tools"

if [[ -z "${VERSION:-}" ]]; then
    if [[ "${GITHUB_REF_NAME:-}" == v* ]]; then
        VERSION="${GITHUB_REF_NAME#v}"
    else
        VERSION="$(sed -n 's/^inline constexpr const char \*kWinampVersion = "\([^"]*\)".*/\1/p' "$ROOT/src/constants.h")"
    fi
fi
if [[ -z "$VERSION" ]]; then
    echo "Could not determine the AppImage version" >&2
    exit 1
fi

EDITION_BUILD="$(sed -n 's/^inline constexpr const char \*kEditionBuild = "\([^"]*\)".*/\1/p' "$ROOT/src/constants.h")"
OUTPUT="${OUTPUT:-"$BUILD_DIR/Winamp-Steventechno-Edition-build${EDITION_BUILD}-x86_64.AppImage"}"

echo "Building Winamp ${VERSION} AppImage"
echo "  source: $ROOT"
echo "  output: $OUTPUT"

export QMAKE="${QMAKE:-qmake6}"
QT_VERSION="$("$QMAKE" -query QT_VERSION)"
QT_PLUGINS="$("$QMAKE" -query QT_INSTALL_PLUGINS)"
QT_PREFIX="$("$QMAKE" -query QT_INSTALL_PREFIX)"
echo "  Qt:     $QT_VERSION ($QT_PREFIX)"
# QAudioBufferOutput arrived in Qt 6.8. Without it the equalizer, spectrum,
# Milkdrop, and balance are compiled out.
if [[ "$(printf '%s\n' 6.8.0 "$QT_VERSION" | sort -V | head -n1)" != "6.8.0" ]]; then
    echo "The AppImage needs Qt 6.8 or newer, found $QT_VERSION. Set QMAKE to a newer Qt." >&2
    exit 1
fi
# Qt 6.8.3 never starts an MP3 that has embedded cover art. 6.8.2 and 6.9 do.
if [[ "$QT_VERSION" == "6.8.3" ]]; then
    echo "Qt 6.8.3 cannot play MP3 files with cover art. Use 6.8.2, or 6.9 and newer." >&2
    exit 1
fi
# QAudioBufferOutput only works with Qt's FFmpeg backend.
for plugin in multimedia/libffmpegmediaplugin.so platformthemes/libqxdgdesktopportal.so; do
    if [[ ! -f "$QT_PLUGINS/$plugin" ]]; then
        echo "Qt is missing $plugin" >&2
        exit 1
    fi
done

cmake -S "$ROOT" -B "$BUILD_DIR/build" -G Ninja \
    -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$BUILD_DIR/build" --parallel "$(nproc)"
# The AVS engine and presets. WITH_AVS=0 leaves them out.
if [[ "${WITH_AVS:-1}" == 1 ]]; then
    bash "$ROOT/packaging/avs/build.sh" "$BUILD_DIR/build"
else
    rm -rf "$BUILD_DIR/build/avs"
fi
rm -rf "$APPDIR"
cmake --install "$BUILD_DIR/build" --prefix "$APPDIR/usr"

# projectM presets and a font, so Milkdrop works without host packages.
if [[ -d /usr/share/projectM/presets ]]; then
    mkdir -p "$APPDIR/usr/share/projectM"
    cp -a /usr/share/projectM/presets "$APPDIR/usr/share/projectM/"
fi
font_src=""
for candidate in \
    /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
    /usr/share/fonts/truetype/ttf-dejavu/DejaVuSans.ttf
do
    if [[ -f "$candidate" ]]; then
        font_src="$candidate"
        break
    fi
done
if [[ -n "$font_src" ]]; then
    mkdir -p "$APPDIR/usr/share/fonts/truetype/dejavu"
    cp -a "$font_src" "$APPDIR/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
fi

# Filename version wins over the string baked in at configure time, so a
# v* tag still produces AppStream metadata for that version.
metainfo="$APPDIR/usr/share/metainfo/io.github.lord3nd3r.winamp.metainfo.xml"
if [[ -f "$metainfo" ]]; then
    sed -i "s/<release version=\"[^\"]*\"/<release version=\"${VERSION}\"/" "$metainfo"
fi

if [[ ! -x "$APPDIR/usr/bin/winamp-mtp" ]]; then
    echo "winamp-mtp was not built. Install libmtp-dev" >&2
    exit 1
fi

mkdir -p "$TOOLS"
download() {
    local url="$1" dest="$2"
    if [[ ! -f "$dest" ]]; then
        curl -fsSL "$url" -o "$dest"
        chmod +x "$dest"
    fi
}
download "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" \
    "$TOOLS/linuxdeploy-x86_64.AppImage"
download "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage" \
    "$TOOLS/linuxdeploy-plugin-qt-x86_64.AppImage"

export APPIMAGE_EXTRACT_AND_RUN=1
export ARCH=x86_64
# offscreen is what headless smoke tests and QT_QPA_PLATFORM=offscreen use.
export EXTRA_PLATFORM_PLUGINS="${EXTRA_PLATFORM_PLUGINS:-libqwayland-egl.so;libqwayland-generic.so;libqoffscreen.so}"
export LDAI_OUTPUT="$OUTPUT"
# Only a published release may say where updates are. Tools such as Gear Lever
# offer any other file found there as an update, even when it is an older build.
unset LDAI_UPDATE_INFORMATION UPDATE_INFORMATION
if [[ "${APPIMAGE_RELEASE:-}" == 1 ]]; then
    export LDAI_UPDATE_INFORMATION="gh-releases-zsync|ffseestevanli-oss|winamp-linux-st-edition|latest|Winamp-*x86_64.AppImage.zsync"
    export UPDATE_INFORMATION="$LDAI_UPDATE_INFORMATION"
fi
export VERSION

# OpenSSL is how Qt reaches https streams. Pass the SONAME explicitly so it
# is bundled even when linuxdeploy would otherwise leave it on the host.
ldconfig -p > "$BUILD_DIR/ldconfig.txt" || true
ssl_lib="$(awk '/libssl\.so\./ { print $NF; exit }' "$BUILD_DIR/ldconfig.txt")"
crypto_lib="$(awk '/libcrypto\.so\./ { print $NF; exit }' "$BUILD_DIR/ldconfig.txt")"
# HarfBuzz is pulled in by Qt's text stack and is not part of the graphics
# driver set linuxdeploy leaves on the host. FriBidi is the same story.
harfbuzz_lib="$(awk '/libharfbuzz\.so\./ { print $NF; exit }' "$BUILD_DIR/ldconfig.txt")"
fribidi_lib="$(awk '/libfribidi\.so\./ { print $NF; exit }' "$BUILD_DIR/ldconfig.txt")"
# libmtp brings libgcrypt, which needs a libgpg-error at least as new as the one
# it was built with. linuxdeploy leaves that on the host, where it can be older.
gpg_error_lib="$(awk '/libgpg-error\.so\./ { print $NF; exit }' "$BUILD_DIR/ldconfig.txt")"
extra_libs=()
[[ -n "$ssl_lib" ]] && extra_libs+=(--library "$ssl_lib")
[[ -n "$crypto_lib" ]] && extra_libs+=(--library "$crypto_lib")
[[ -n "$harfbuzz_lib" ]] && extra_libs+=(--library "$harfbuzz_lib")
[[ -n "$fribidi_lib" ]] && extra_libs+=(--library "$fribidi_lib")
[[ -n "$gpg_error_lib" ]] && extra_libs+=(--library "$gpg_error_lib")

# The portal theme gives the desktop's own file dialog (src/main.cpp selects it).
mkdir -p "$APPDIR/usr/plugins/platformthemes"
cp "$QT_PLUGINS/platformthemes/libqxdgdesktopportal.so" "$APPDIR/usr/plugins/platformthemes/"

(
    cd "$TOOLS"
    ./linuxdeploy-x86_64.AppImage \
        --appdir "$APPDIR" \
        --executable "$APPDIR/usr/bin/winamp" \
        --executable "$APPDIR/usr/bin/winamp-mtp" \
        --desktop-file "$ROOT/winamp.desktop" \
        --icon-file "$ROOT/icons/hicolor/256x256/apps/winamp.png" \
        "${extra_libs[@]}" \
        --deploy-deps-only "$APPDIR/usr/plugins/platformthemes" \
        --plugin qt \
        --output appimage
)

if [[ ! -f "$OUTPUT" ]]; then
    # linuxdeploy sometimes names the file from the desktop Name= field.
    found="$(find "$TOOLS" "$BUILD_DIR" -maxdepth 2 -name 'Winamp*.AppImage' ! -name 'linuxdeploy*' -print -quit || true)"
    if [[ -n "$found" && "$found" != "$OUTPUT" ]]; then
        mv "$found" "$OUTPUT"
    fi
fi
if [[ ! -f "$OUTPUT" ]]; then
    echo "AppImage was not produced at $OUTPUT" >&2
    find "$BUILD_DIR" -name '*.AppImage' -print >&2 || true
    exit 1
fi
chmod +x "$OUTPUT"

update_info="$(readelf --string-dump=.upd_info --wide "$OUTPUT" | grep -o 'gh-releases-zsync.*' || true)"
if [[ "$update_info" != "${UPDATE_INFORMATION:-}" ]]; then
    echo "The AppImage has the wrong update information: '$update_info'" >&2
    exit 1
fi

# appimagetool writes the .zsync next to its working directory, which is the
# tools dir, not necessarily next to LDAI_OUTPUT.
if [[ "${APPIMAGE_RELEASE:-}" == 1 && ! -f "${OUTPUT}.zsync" ]]; then
    zsync_found="$(find "$TOOLS" "$BUILD_DIR" -name "$(basename "$OUTPUT").zsync" -print -quit || true)"
    if [[ -n "$zsync_found" ]]; then
        mv "$zsync_found" "${OUTPUT}.zsync"
    fi
fi
if [[ "${APPIMAGE_RELEASE:-}" == 1 ]]; then
    if [[ ! -f "${OUTPUT}.zsync" ]]; then
        echo "zsync file was not created next to $OUTPUT" >&2
        exit 1
    fi
    echo "zsync: ${OUTPUT}.zsync"
fi

echo "Checking bundled runtime pieces"
if [[ "${WITH_AVS:-1}" == 1 ]]; then
    engine="$APPDIR/usr/libexec/winamp/avs/winamp-avs"
    # Exit code 1 is its answer to a missing argument.
    set +e
    "$engine" </dev/null
    engine_rc=$?
    set -e
    if [[ "$engine_rc" -ne 1 || ! -f "${engine%/*}/LICENSE.TXT" || ! -d "${engine%/*}/presets" ]]; then
        echo "The AVS engine in the AppDir does not run or is incomplete" >&2
        exit 1
    fi
fi
python3 - "$APPDIR" <<'PY'
import os, sys
appdir = sys.argv[1]
required_substrings = [
    "libqxcb.so",
    "libqwayland-generic.so",
    "libqwayland-egl.so",
    "libtag.so",
    "libmtp.so",
    "libgpg-error.so",
    "libprojectM.so",
    "libssl.so",
    "libcrypto.so",
    "libfribidi.so",
]
want_any = [
    ("imageformats", ("libqjpeg.so", "libqico.so", "libqgif.so")),
    ("qt-multimedia", ("libffmpegmediaplugin.so",)),
    ("ffmpeg", ("libavcodec.so",)),
    ("portal file dialog", ("libqxdgdesktopportal.so",)),
    ("tls", ("libqopensslbackend.so",)),
]
found = []
for dirpath, _, files in os.walk(appdir):
    found.extend(files)
missing = [name for name in required_substrings if not any(name in f for f in found)]
for label, options in want_any:
    if not any(opt in f for f in found for opt in options):
        missing.append(label + " (" + " or ".join(options) + ")")
if missing:
    sys.stderr.write("AppDir is missing:\n  " + "\n  ".join(missing) + "\n")
    sys.exit(1)
print("AppDir contains Qt platforms, FFmpeg multimedia, TagLib, projectM, libmtp, and OpenSSL")
PY

# One bundled library built for a newer glibc is enough to break playback on
# older systems, and the build machine itself never notices.
MAX_GLIBC="${MAX_GLIBC:-2.39}"
too_new=""
while IFS= read -r -d '' lib; do
    need="$({ objdump -T "$lib" 2>/dev/null || true; } | { grep -o 'GLIBC_2\.[0-9]*' || true; } | sort -Vu | tail -n1)"
    need="${need#GLIBC_}"
    if [[ -n "$need" && "$(printf '%s\n' "$need" "$MAX_GLIBC" | sort -V | tail -n1)" != "$MAX_GLIBC" ]]; then
        too_new+="  ${lib#"$APPDIR"/} needs glibc $need"$'\n'
    fi
done < <(find "$APPDIR/usr" -type f \( -name '*.so*' -o -path '*/bin/*' \) -print0)
if [[ -n "$too_new" ]]; then
    printf 'These files need a glibc newer than %s:\n%s' "$MAX_GLIBC" "$too_new" >&2
    exit 1
fi
echo "Everything bundled runs on glibc $MAX_GLIBC"

if [[ ! -f "$APPDIR/usr/share/applications/winamp.desktop" ]]; then
    echo "Desktop file was not installed into the AppDir" >&2
    exit 1
fi
if ! find "$APPDIR/usr/share/icons" -name 'winamp.png' | grep -q .; then
    echo "Themed winamp icon is missing from the AppDir" >&2
    exit 1
fi
metainfo="$APPDIR/usr/share/metainfo/io.github.lord3nd3r.winamp.metainfo.xml"
if [[ ! -f "$metainfo" ]]; then
    echo "AppStream metainfo is missing from the AppDir" >&2
    exit 1
fi
if ! grep -q "<release version=\"${VERSION}\"" "$metainfo"; then
    echo "AppStream metadata is not version ${VERSION}" >&2
    exit 1
fi

echo "Built $OUTPUT"
ls -lh "$OUTPUT" "${OUTPUT}.zsync" 2>/dev/null || ls -lh "$OUTPUT"

if [[ "${APPIMAGE_SMOKE:-}" == "1" ]]; then
    echo "Smoke test: --help / --version / offscreen / --cli"
    help_text="$("$OUTPUT" --help)"
    grep -q "Winamp ${VERSION}" <<<"$help_text"
    grep -q -- "--cli" <<<"$help_text"
    "$OUTPUT" --version | grep -q "Winamp ${VERSION}"

    export HOME="$BUILD_DIR/smoke-home"
    mkdir -p "$HOME"
    smoke_log="$BUILD_DIR/smoke-offscreen.log"
    set +e
    QT_QPA_PLATFORM=offscreen timeout 8 "$OUTPUT" >"$smoke_log" 2>&1
    smoke_rc=$?
    set -e
    if [[ "$smoke_rc" -ne 124 && "$smoke_rc" -ne 0 ]]; then
        echo "Offscreen launch exited $smoke_rc" >&2
        cat "$smoke_log" >&2 || true
        exit 1
    fi
    if grep -E "error while loading shared libraries|undefined symbol|^Aborted" "$smoke_log"; then
        echo "Offscreen launch failed" >&2
        exit 1
    fi

    tone="$BUILD_DIR/tone.wav"
    python3 - "$tone" <<'PY'
import math, struct, sys, wave
path = sys.argv[1]
rate = 44100
n = rate // 5
with wave.open(path, "w") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(rate)
    frames = b"".join(
        struct.pack("<h", int(32767 * 0.2 * math.sin(2 * math.pi * 440 * i / rate)))
        for i in range(n)
    )
    w.writeframes(frames)
PY
    cli_log="$BUILD_DIR/smoke-cli.log"
    set +e
    # 'q' quits the terminal UI. A missing multimedia backend shows up here.
    printf 'q' | QT_QPA_PLATFORM=offscreen timeout 20 "$OUTPUT" --cli "$tone" >"$cli_log" 2>&1
    cli_rc=$?
    set -e
    tui_log="$HOME/.cache/winamp/winamp-tui.log"
    if grep -E "error while loading shared libraries|undefined symbol|no decoder available|Could not find audio backend|Failed to create media backend" "$cli_log" "$tui_log" 2>/dev/null; then
        echo "CLI playback smoke test reported a broken audio backend" >&2
        cat "$cli_log" >&2 || true
        exit 1
    fi
    if [[ "$cli_rc" -ne 0 && "$cli_rc" -ne 124 ]]; then
        echo "CLI smoke test exited $cli_rc" >&2
        cat "$cli_log" >&2 || true
        cat "$tui_log" >&2 || true
        exit 1
    fi
    echo "Smoke tests passed"
fi
