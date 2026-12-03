#!/usr/bin/env bash
#
# mayhem/build.sh — build the dosbox-x fuzz harnesses, their standalone reproducers, and the test
# runners mayhem/test.sh uses. Runs in the commit image as `mayhem` in /mayhem (re-runnable, offline).
#
# dosbox-x is one large SDL emulator binary (autotools); its self-contained parsers are compiled here
# straight from the upstream sources with the sanitizer flags, the way upstream's own Makefiles
# compile them into the emulator:
#   fuzz_agent_json             src/agent/protocol/agent_protocol.cpp   (agent server JSON / JSON-RPC)
#   fuzz_agent_debugger_output  src/agent/parser/debugger_output_parser.cpp
#   fuzz_chd                    src/libs/libchdr (CHD CD images; #included like src/dos/cdrom_image.cpp does)
#   fuzz_zmbv                   src/libs/zmbv/zmbv.cpp (ZMBV video codec decoder)
#   fuzz_qcow2                  src/ints/qcow2_disk.cpp (QCOW2 disk images, as IMGMOUNT opens them)
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

SRC="${SRC:-/mayhem}"
cd "$SRC"
B="$SRC/mayhem/build"          # gitignored by mayhem/.gitignore
mkdir -p "$B/test"

# Same defines the agent code is compiled with in the emulator (configure: --enable-debug + agent).
AGENT_DEFS="-DC_DEBUG=1 -DC_DOSBOX_AGENT=1"
INC="-I$SRC/include -I$SRC/mayhem/shim -I$SRC/src/libs/zmbv -I$SRC"
FUZZ_C="$SANITIZER_FLAGS $DEBUG_FLAGS -O1"
FUZZ_CXX="$FUZZ_C -std=c++17"

# 1)+2) Sanitized project objects and harnesses, built twice: with SanCov (-fsanitize=fuzzer-no-link)
# for the libFuzzer binaries, and without it for the standalone reproducers (which have no libFuzzer
# runtime to provide the coverage callbacks).
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
build_variant() {  # build_variant <dir> <extra flags> <link flags> <name suffix>
  local d="$B/$1" extra="$2" linkf="$3" suffix="$4"
  mkdir -p "$d"
  local CXXF="$FUZZ_CXX $extra"
  $CXX $CXXF $AGENT_DEFS $INC -c src/agent/protocol/agent_protocol.cpp -o "$d/agent_protocol.o"
  $CXX $CXXF $AGENT_DEFS $INC -c src/agent/parser/debugger_output_parser.cpp -o "$d/debugger_output_parser.o"
  # -fno-sanitize=enum: DecompressFrame casts the keyframe's format byte to zmbv_format_t before
  # SetupBuffers validates it in a switch; UBSan's enum check fires on that load for nearly every
  # input and would hide everything else. The rest of UBSan and ASan stay on and halting.
  $CXX $CXXF -fno-sanitize=enum $INC -c src/libs/zmbv/zmbv.cpp -o "$d/zmbv.o"
  $CXX $FUZZ_CXX -c mayhem/lsan_off.cc -o "$d/lsan_off.o"
  local spec name objs libs
  for spec in "fuzz_agent_json:agent_protocol.o:" \
              "fuzz_agent_debugger_output:debugger_output_parser.o:" \
              "fuzz_chd::-lz -lm" \
              "fuzz_zmbv:zmbv.o:-lz -lm"; do
    IFS=: read -r name objs libs <<<"$spec"
    # -fno-sanitize=function,alignment on fuzz_chd only (its TU #includes all of libchdr). Both fire
    # in lzma_codec_init on EVERY CHD whose header names lzma/cdlz, before a byte of input is decoded,
    # and would hide the whole LZMA decoder: libchdr installs lzma_fast_alloc(void*, size_t) as an
    # ISzAlloc callback typed (const ISzAlloc*, size_t) (LzmaEnc_Create), and LzmaEnc_WriteProperties
    # stores the dict size with an unaligned SetUi32. The rest of UBSan and ASan stay on and halting.
    local hflags=""
    [ "$name" = fuzz_chd ] && hflags="-fno-sanitize=function,alignment"
    # shellcheck disable=SC2086
    $CXX $CXXF $hflags $AGENT_DEFS $INC -c "mayhem/harnesses/$name.cpp" -o "$d/$name.o"
    # shellcheck disable=SC2086
    $CXX $FUZZ_CXX $linkf "$d/$name.o" ${objs:+"$d/$objs"} "$d/lsan_off.o" $libs -o "$SRC/$name$suffix"
  done
  # QCOW2: an emulator source, so it needs the emulator headers (config.h from mayhem/shim-emu, SDL2
  # headers for cdrom.h). Only QCow2Image is exercised; fuzz_qcow2_env.cpp supplies the logging sink
  # and aborting stand-ins for the imageDisk base of the (never constructed) QCow2Disk wrapper.
  local EMU_INC="-I$SRC/mayhem/shim-emu -I$SRC/include -I$SRC/src $(pkg-config --cflags-only-I sdl2)"
  $CXX $CXXF $EMU_INC -c src/ints/qcow2_disk.cpp -o "$d/qcow2_disk.o"
  $CXX $CXXF $EMU_INC -c mayhem/harnesses/fuzz_qcow2.cpp -o "$d/fuzz_qcow2.o"
  $CXX $FUZZ_CXX $EMU_INC -c mayhem/harnesses/fuzz_qcow2_env.cpp -o "$d/fuzz_qcow2_env.o"
  $CXX $FUZZ_CXX $linkf "$d/fuzz_qcow2.o" "$d/qcow2_disk.o" "$d/fuzz_qcow2_env.o" "$d/lsan_off.o" -o "$SRC/fuzz_qcow2$suffix"
}
build_variant fuzz "-fsanitize=fuzzer-no-link" "$LIB_FUZZING_ENGINE" ""
build_variant standalone "" "$B/standalone_main.o" "-standalone"

# 3) Test runners, NORMAL flags (no sanitizers): upstream's gtest suite for the agent parser
#    (tests/agent/agent_parser_tests.cpp) and mayhem's known-answer tests for the fuzzed code.
TEST_CXX="-O1 -std=c++17 $COVERAGE_FLAGS"
$CXX $TEST_CXX $AGENT_DEFS $INC -c src/agent/protocol/agent_protocol.cpp -o "$B/test/agent_protocol.o"
$CXX $TEST_CXX $AGENT_DEFS $INC -c src/agent/parser/debugger_output_parser.cpp -o "$B/test/debugger_output_parser.o"
$CXX $TEST_CXX $INC -c src/libs/zmbv/zmbv.cpp -o "$B/test/zmbv.o"
# googletest is bundled upstream: headers in include/gtest, sources in tests/gtest.
GTEST_OBJS=()
for f in tests/gtest/*.cc; do
  o="$B/test/gtest-$(basename "$f" .cc).o"
  $CXX $TEST_CXX -I"$SRC/include" -c "$f" -o "$o"
  GTEST_OBJS+=("$o")
done
$CXX $TEST_CXX $AGENT_DEFS $INC tests/agent/agent_parser_tests.cpp mayhem/selftest/gtest_main.cpp \
  "$B/test/debugger_output_parser.o" "${GTEST_OBJS[@]}" -pthread $COVERAGE_FLAGS -o "$B/test/agent_parser_tests"
$CXX $TEST_CXX $AGENT_DEFS $INC mayhem/selftest/known_answer.cpp "$B/test/agent_protocol.o" \
  "$B/test/debugger_output_parser.o" "$B/test/zmbv.o" -lz $COVERAGE_FLAGS -o "$B/test/known_answer"
echo "build.sh: done"
