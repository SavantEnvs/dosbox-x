// Fuzz CHD CD-image loading as dosbox-x does it (src/dos/cdrom_image.cpp CHDFile + LoadChdFile):
// chd_open on the image file, then the CD track metadata walk and hunk reads.
// libchdr is compiled into dosbox-x by #including its .c files from cdrom_image.cpp; we do the same.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

#include "src/libs/libchdr/chd.h"
#include "src/libs/libchdr/libchdr_chd.c"
#include "src/libs/libchdr/libchdr_cdrom.c"
#include "src/libs/libchdr/libchdr_flac.c"
#include "src/libs/libchdr/libchdr_huffman.c"
#include "src/libs/libchdr/libchdr_bitstream.c"
#include "src/libs/libchdr/lzma/LzmaDec.c"
#include "src/libs/libchdr/lzma/LzmaEnc.c"
#include "src/libs/libchdr/lzma/LzFind.c"
#include "src/libs/libchdr/zstd/common/entropy_common.c"
#include "src/libs/libchdr/zstd/common/error_private.c"
#include "src/libs/libchdr/zstd/common/fse_decompress.c"
#include "src/libs/libchdr/zstd/common/zstd_common.c"
// dosbox-x gets the XXH64 symbols zstd needs from elsewhere in the emulator link; build zstd's own.
#include "src/libs/libchdr/zstd/common/xxhash.c"
#include "src/libs/libchdr/zstd/decompress/huf_decompress.c"
#include "src/libs/libchdr/zstd/decompress/zstd_decompress_block.c"
#include "src/libs/libchdr/zstd/decompress/zstd_decompress.c"
#include "src/libs/libchdr/zstd/decompress/zstd_ddict.c"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const char* dir = getenv("TMPDIR");
    char path[4096];
    snprintf(path, sizeof(path), "%s/fuzz_chd_XXXXXX", (dir && *dir) ? dir : "/tmp");
    int fd = mkstemp(path);
    if (fd < 0) return 0;
    size_t off = 0;
    while (off < size) {
        ssize_t w = write(fd, data + off, size - off);
        if (w <= 0) break;
        off += (size_t)w;
    }
    close(fd);

    chd_file* chd = NULL;
    if (chd_open(path, CHD_OPEN_READ, NULL, &chd) == CHDERR_NONE) {
        const chd_header* header = chd_get_header(chd);
        // Track metadata, as CDROM_Interface_Image::LoadChdFile reads it.
        char metadata[256];
        uint32_t count = 0, tag = 0;
        uint8_t flags = 0;
        for (uint32_t i = 0; i < 100; i++) {
            if (chd_get_metadata(chd, CDROM_TRACK_METADATA2_TAG, i, metadata, sizeof(metadata), &count, &tag, &flags) != CHDERR_NONE &&
                chd_get_metadata(chd, CDROM_TRACK_METADATA_TAG, i, metadata, sizeof(metadata), &count, &tag, &flags) != CHDERR_NONE)
                break;
        }
        // Hunk reads, as CHDFile::read does (bounded by the header's hunk count).
        if (header && header->hunkbytes && header->hunkbytes <= (1u << 20)) {
            uint8_t* buf = new uint8_t[header->hunkbytes];
            const uint32_t n = header->hunkcount < 16 ? header->hunkcount : 16;
            for (uint32_t h = 0; h < n; h++) chd_read(chd, h, buf);
            delete[] buf;
        }
        chd_close(chd);
    }
    unlink(path);
    return 0;
}
