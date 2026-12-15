#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# Run upstream's ctest suite (cmake/tests/unit.cmake), built by mayhem/build.sh with upstream's CMake.
# Upstream's tests assert decoded samples, token ids, offsets, normalized text, ... (test_assert.h)
# and exit non-zero on a failed assertion. ctest's verdict is exit status only, so a test also has
# to have written output: every one of these tests prints its results, and a program neutered to
# exit before main() prints nothing. Counts come from ctest's JUnit report.
# Two upstream tests print nothing when they pass (their asserts only print on failure), so they are
# judged by exit status alone; the other tests still make a neutered program fail the suite.
SILENT_TESTS="rknn_engine_test server_pcm16_encode_test"
B="$SRC/build-mayhem-ctest"
[ -f "$B/CTestTestfile.cmake" ] || { echo "missing $B — run mayhem/build.sh first" >&2; emit_ctrf "cmake-ctest" 0 1; exit 1; }
junit="$(mktemp "${TMPDIR:-/tmp}/audiocpp-ctest.XXXXXX.xml")"
ctest --test-dir "$B" --output-on-failure --parallel "$MAYHEM_JOBS" --output-junit "$junit" \
      --test-output-size-passed 65536 --test-output-size-failed 65536
counts="$(python3 -I - "$junit" "$SILENT_TESTS" <<'PY'
import sys, xml.etree.ElementTree as ET
silent = set(sys.argv[2].split())
p = f = s = 0
for tc in ET.parse(sys.argv[1]).getroot().iter("testcase"):
    name, status = tc.get("name"), tc.get("status")
    out = "".join(e.text or "" for e in tc.iter("system-out"))
    if status == "notrun" or tc.find("skipped") is not None:
        s += 1; print(f"SKIP {name}", file=sys.stderr)
    elif status == "run" and tc.find("failure") is None and tc.find("error") is None and (out.strip() or name in silent):
        p += 1
    else:
        f += 1; print(f"FAIL {name} (status={status}, output={len(out.strip())} bytes)", file=sys.stderr)
print(p, f, s)
PY
)" || counts="0 1 0"
rm -f "$junit"
read -r passed failed skipped <<<"$counts"
[ "$passed" -gt 0 ] || failed=$((failed + 1))
emit_ctrf "cmake-ctest" "$passed" "$failed" "$skipped"
