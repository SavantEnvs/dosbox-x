// Link-time environment for fuzz_qcow2. qcow2_disk.cpp also defines QCow2Disk, the imageDisk
// subclass IMGMOUNT mounts; the harness drives the QCow2Image it wraps, never constructs a QCow2Disk,
// and so never runs these. imageDisk's real definitions (src/ints/bios_disk.cpp) need the whole
// emulator (BIOS, DOS, IDE), so the base-class members here abort if anything ever reaches them.
// The logging entry points are sinks: log output is not part of what is fuzzed.
#include "config.h"
#include "bios_disk.h"

#include <cstdlib>

void LOG::operator()(char const*, ...) {}

imageDisk::imageDisk(FILE*, const char*, uint64_t, bool) { abort(); }
imageDisk::~imageDisk() { abort(); }
Int13Status imageDisk::Read_Sector(uint32_t, uint32_t, uint32_t, void*, unsigned int) { abort(); }
Int13Status imageDisk::Write_Sector(uint32_t, uint32_t, uint32_t, const void*, unsigned int) { abort(); }
Int13Status imageDisk::Read_AbsoluteSector(uint32_t, void*) { abort(); }
Int13Status imageDisk::Write_AbsoluteSector(uint32_t, const void*) { abort(); }
void imageDisk::UpdateFloppyType(void) { abort(); }
void imageDisk::Set_Reserved_Cylinders(Bitu) { abort(); }
uint32_t imageDisk::Get_Reserved_Cylinders() { abort(); }
void imageDisk::Set_Geometry(uint32_t, uint32_t, uint32_t, uint32_t) { abort(); }
void imageDisk::Get_Geometry(uint32_t*, uint32_t*, uint32_t*, uint32_t*) { abort(); }
uint8_t imageDisk::GetBiosType(void) { abort(); }
uint32_t imageDisk::getSectSize(void) { abort(); }
