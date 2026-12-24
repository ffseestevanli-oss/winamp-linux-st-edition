// The AVS engine process. Built for 32-bit x86 by packaging/avs/build.sh,
// because the engine has 32-bit assembly. No Qt dependency.
//
// Usage: winamp-avs <folder with the pictures that presets refer to>
#include "avs_protocol.h"
#include <avs.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unistd.h>
#include <vector>

namespace {
// The engine leaves beat detection to its host. These are the rules of
// Winamp's AVS plug-in (Copyright 2005 Nullsoft, Inc., see LICENSE.TXT).
class BeatDetector {
public:
    bool feed(const Avs::Request &wave) {
        float left = 0, right = 0;
        for (int i = 0; i < Avs::samples; ++i) {
            left += std::fabs(wave.left[i]);
            right += std::fabs(wave.right[i]);
        }
        const int level = static_cast<int>(std::max(left, right) * 127.f);
        bool beat = false;
        peak = (peak * 125 + quiet * 3) / 128;
        ++since;
        if (level >= peak * 34 / 32 && level > Avs::samples * 16) {
            if (since > 0) {
                since = 0;
                beat = true;
            }
            peak = (level + lastPeak) / 2;
            lastPeak = level;
        } else if (level > quiet) {
            quiet = level;
        } else {
            quiet = quiet * 14 / 16;
        }
        return beat;
    }

private:
    int peak = 0, quiet = 0, lastPeak = 0, since = 0;
};
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    // The engine prints diagnostics on stdout. Reserve the original pipe for pixels.
    FILE *out = fdopen(dup(STDOUT_FILENO), "wb");
    if (!out || !freopen("/dev/null", "w", stdout)) return 2;

    // The engine has fixed-size buffers for this path, so keep it short.
    if (chdir(argv[1]) != 0) return 3;
    const auto engine = avs_init(".", AVS_AUDIO_EXTERNAL, AVS_BEAT_EXTERNAL);
    if (!engine) return 3;
    std::vector<uint32_t> pixels;
    Avs::Request request;
    BeatDetector beats;
    int64_t position = 0;
    while (fread(&request, sizeof request, 1, stdin) == 1) {
        if (!request.rate || !request.width || !request.height || request.width % 4 || request.height % 2 ||
            request.width > Avs::maxWidth || request.height > Avs::maxHeight || request.pathBytes > Avs::maxPath)
            return 4;
        Avs::Reply reply{Avs::Ok, request.width, request.height};
        if (request.pathBytes) {
            std::string path(request.pathBytes, '\0');
            if (fread(&path[0], path.size(), 1, stdin) != 1) break;
            if (!avs_preset_load(engine, path.c_str())) reply.status = Avs::BadPreset;
            pixels.clear();
        }
        if (reply.status == Avs::Ok) {
            // The engine draws over the previous frame, so keep it between requests.
            const size_t count = size_t(request.width) * request.height;
            if (pixels.size() != count) pixels.assign(count, 0);
            position += Avs::samples;
            avs_audio_set(engine, request.left, request.right, Avs::samples, request.rate, position);
            if (!avs_render_frame(engine, pixels.data(), request.width, request.height, -1,
                                  beats.feed(request), AVS_PIXEL_RGB0_8))
                return 5;
        }
        if (fwrite(&reply, sizeof reply, 1, out) != 1) break;
        if (reply.status == Avs::Ok && fwrite(pixels.data(), 4, pixels.size(), out) != pixels.size()) break;
        if (fflush(out) != 0) break;
    }
    avs_free(engine);
    return 0;
}
