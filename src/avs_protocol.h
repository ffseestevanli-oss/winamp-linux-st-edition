#pragma once

#include <cstdint>

// The player is 64-bit and the AVS engine is 32-bit, so the engine runs as a
// separate process. Both run on the same x86 machine and use fixed-width fields.
//
// The player writes a Request, followed by pathBytes of preset path when it
// wants another preset. The helper answers each one with a Reply, followed by
// width * height RGB32 pixels when status is Ok.
namespace Avs {
constexpr int samples = 576;      // one complete AVS waveform
constexpr int maxWidth = 1920;
constexpr int maxHeight = 1200;
constexpr int maxPath = 4096;

struct Request {
    uint32_t rate;
    uint32_t width;               // a multiple of 4
    uint32_t height;              // a multiple of 2
    uint32_t pathBytes;
    float left[samples];
    float right[samples];
};
static_assert(sizeof(Request) == 16 + samples * 8, "the layout must not depend on the compiler");

enum Status : uint32_t { Ok = 0, BadPreset = 1 };

struct Reply {
    uint32_t status;
    uint32_t width;
    uint32_t height;
};
static_assert(sizeof(Reply) == 12, "the layout must not depend on the compiler");
}
