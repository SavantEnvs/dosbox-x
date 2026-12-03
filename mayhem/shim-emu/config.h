/* Minimal Linux x86-64 config.h for compiling individual dosbox-x emulator sources in the mayhem
   harness build (autoconf's config.h comes from ./configure, which the harness build does not run;
   values mirror a default 64-bit Linux configure, with optional subsystems left undefined). */
#ifndef MAYHEM_SHIM_EMU_CONFIG_H
#define MAYHEM_SHIM_EMU_CONFIG_H
#define LINUX 1
#define C_SDL2 1
#define C_TARGETCPU X86_64
#define C_FPU 1
#define C_UNALIGNED_MEMORY 1
#define C_LIBZ 1
#define C_LIBPNG 1
#define C_SSHOT 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define SIZEOF_INT_P 8
#define SIZEOF_UNSIGNED_CHAR 1
#define SIZEOF_UNSIGNED_INT 4
#define SIZEOF_UNSIGNED_LONG 8
#define SIZEOF_UNSIGNED_LONG_LONG 8
#define SIZEOF_UNSIGNED_SHORT 2
#define DB_FASTCALL
#define GCC_ATTRIBUTE(x) __attribute__ ((x))
#define GCC_UNLIKELY(x) __builtin_expect((x),0)
#define GCC_LIKELY(x) __builtin_expect((x),1)
#define INLINE inline __attribute__((always_inline))
#define fseeko64 fseeko
#define ftello64 ftello
#define off64_t off_t
#include <cstdint>
typedef uintptr_t Bitu;   /* as acinclude.m4's AH_BOTTOM */
typedef intptr_t Bits;
typedef double Real64;
#endif
