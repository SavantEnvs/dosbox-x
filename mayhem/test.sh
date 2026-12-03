#!/usr/bin/env bash
#
# mayhem/test.sh — run the test runners mayhem/build.sh produced (no compiling here):
#   * upstream's gtest suite tests/agent/agent_parser_tests.cpp (agent debugger-output parser), and
#   * mayhem/selftest/known_answer.cpp: known-answer checks of the fuzzed code (agent JSON/JSON-RPC
#     parse + canonical form, debugger register parser, ZMBV compress->decompress pixel round trip).
# Emits a CTRF report; exits non-zero iff a test failed.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"
SRC="${SRC:-/mayhem}"
cd "$SRC"
B="$SRC/mayhem/build/test"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

for t in agent_parser_tests known_answer; do
  [ -x "$B/$t" ] || { echo "missing test runner $B/$t (run mayhem/build.sh)" >&2; emit_ctrf "gtest+known-answer" 0 1; exit 1; }
done

passed=0; failed=0

# gtest: count "[       OK ]" / "[  FAILED  ]" lines; expect exactly the suite's 2 tests to pass.
gout=$("$B/agent_parser_tests" 2>&1); grc=$?
echo "$gout"
gp=$(grep -c '^\[       OK \]' <<<"$gout" || true)
gf=$(grep -c '^\[  FAILED  \] [A-Za-z]' <<<"$gout" || true)
expected_g=$(grep -c '^TEST(' tests/agent/agent_parser_tests.cpp)
if [ "$grc" -ne 0 ] || [ "$gp" -ne "$expected_g" ]; then
  missing=$(( expected_g - gp - gf )); [ "$missing" -gt 0 ] || missing=0
  gf=$(( gf + missing )); [ "$gf" -gt 0 ] || gf=1
fi
passed=$((passed + gp)); failed=$((failed + gf))

# known-answer runner: "PASS <name>" / "FAIL <name>" per check, then "SUMMARY passed=N failed=M".
kout=$("$B/known_answer" 2>&1); krc=$?
echo "$kout"
kp=$(grep -c '^PASS ' <<<"$kout" || true)
kf=$(grep -c '^FAIL ' <<<"$kout" || true)
expected_k=20
if [ "$krc" -ne 0 ] || ! grep -q "^SUMMARY passed=$kp failed=0$" <<<"$kout" || [ "$kp" -ne "$expected_k" ]; then
  missing=$(( expected_k - kp - kf )); [ "$missing" -gt 0 ] || missing=0
  kf=$(( kf + missing )); [ "$kf" -gt 0 ] || kf=1
fi
passed=$((passed + kp)); failed=$((failed + kf))

emit_ctrf "gtest+known-answer" "$passed" "$failed"
