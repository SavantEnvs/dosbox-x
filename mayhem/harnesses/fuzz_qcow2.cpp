// Fuzz QCOW2 disk-image reading (src/ints/qcow2_disk.cpp), the way IMGMOUNT opens a .qcow2 image
// (src/dos/dos_programs.cpp): QCow2Image::read_header, the same magic/version/cluster-size checks,
// then the QCow2Image the QCow2Disk wraps, reading sectors through its L1/L2 cluster tables.
#include "config.h"
#include "qcow2_disk.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

// The emulator's logging sink (src/debug/debug_gui.cpp); the harness discards log output.
void DEBUG_ShowMsg(char const*, ...) {}  // (with LOG::operator() in fuzz_qcow2_env.cpp)

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const char* dir = getenv("TMPDIR");
    char path[4096];
    snprintf(path, sizeof(path), "%s/fuzz_qcow2_XXXXXX", (dir && *dir) ? dir : "/tmp");
    int fd = mkstemp(path);
    if (fd < 0) return 0;
    size_t off = 0;
    while (off < size) {
        ssize_t w = write(fd, data + off, size - off);
        if (w <= 0) break;
        off += (size_t)w;
    }
    close(fd);

    FILE* f = fopen(path, "rb");
    if (f) {
        QCow2Image::QCow2Header header = QCow2Image::read_header(f);
        const uint32_t sector_size = 512;  // IMGMOUNT's default
        // Same acceptance test as IMGMOUNT; cluster_bits < 32 keeps the caller's `1u << cluster_bits`
        // defined (that shift lives in dos_programs.cpp, which this harness does not reach).
        if (header.magic == QCow2Image::magic && (header.version == 2 || header.version == 3) &&
            header.cluster_bits < 32 && ((1u << header.cluster_bits) % sector_size) == 0) {
            setbuf(f, NULL);
            QCow2Image* image = new QCow2Image(header, f, path, sector_size);
            uint8_t sector[512];
            const uint64_t total = header.size / sector_size;
            for (uint32_t i = 0; i < 64 && i < total; i++) {
                // first sectors, then a spread across the virtual disk
                const uint32_t s = i < 32 ? i : (uint32_t)((total / 32) * (i - 32));
                image->read_sector(s, sector);
            }
            delete image;
        }
        fclose(f);
    }
    unlink(path);
    return 0;
}
