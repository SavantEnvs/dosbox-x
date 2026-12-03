// Fuzz the ZMBV video codec's decoder (src/libs/zmbv/zmbv.cpp, VideoCodec::DecompressFrame),
// which parses keyframe headers, inflates with zlib and applies block vectors.
// Input: 2 bytes frame size (width, height in units of 8 px, 1..64), then a sequence of frames,
// each a 2-byte little-endian length followed by that many bytes of ZMBV frame data.
#include <zlib.h>  // zmbv.h uses z_stream without including zlib.h (zmbv.cpp includes it first)
#include "zmbv.h"
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <vector>

void Msg(const char fmt[], ...) { (void)fmt; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 2) return -1;
    const int width = 8 * (1 + (data[0] % 64));
    const int height = 8 * (1 + (data[1] % 64));
    data += 2; size -= 2;
    VideoCodec codec;
    if (!codec.SetupDecompress(width, height)) return 0;
    for (int frames = 0; frames < 16 && size >= 2; frames++) {
        size_t len = (size_t)data[0] | ((size_t)data[1] << 8);
        data += 2; size -= 2;
        if (len > size) len = size;
        // DecompressFrame reads the tag byte before checking size; callers (the AVI/ZMBV player
        // paths) only hand it non-empty frames, so skip empty ones rather than pass a NULL buffer.
        if (len == 0) continue;
        std::vector<uint8_t> frame(data, data + len);  // DecompressFrame takes a mutable buffer
        codec.DecompressFrame(frame.data(), (int)frame.size());
        data += len; size -= len;
    }
    return 0;
}
