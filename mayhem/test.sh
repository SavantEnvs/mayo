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

# Runs all five of upstream's QtTest suites (test-base, test-io, test-graphics, test-measure,
# test-app), built by build.sh in build-tests/ with normal flags. They assert values: property/variant
# conversions, unit system, string conv, mesh utils, measurements (test-measure), GuiDocument/
# GuiApplication entity mapping (test-graphics), recent files / UI state / QString utils (test-app),
# and test-io imports tests/inputs/* (STEP/IGES/BREP/STL/OBJ/glTF/PLY/OFF/DXF) and checks entity
# counts, shapes and exported files. Counts come from each runner's "Totals:" line.
# Qt itself runs on the offscreen platform plugin. OpenCascade's V3d viewer (GraphicsScene, used by
# GuiDocument in test-graphics and by test-io's ImageWriter_* tests) opens an X display connection
# and a GLX context, so every suite runs under xvfb-run with Mesa's software GL (Dockerfile).
export QT_QPA_PLATFORM=offscreen
command -v xvfb-run >/dev/null || { echo "xvfb-run missing (the Dockerfile installs xvfb)" >&2; emit_ctrf "qttest" 0 1; exit 1; }
passed=0; failed=0; skipped=0
for t in test-base test-io test-graphics test-measure test-app; do
  bin="$SRC/build-tests/$t"
  if [ ! -x "$bin" ]; then echo "missing $bin (build.sh did not build it)" >&2; failed=$((failed+1)); continue; fi
  out=$(cd "$SRC/build-tests" && xvfb-run -a "$bin" -txt 2>&1); rc=$?
  printf '%s\n' "$out" | grep -E '^(FAIL!|Totals:)' || true
  totals=$(printf '%s\n' "$out" | grep -E '^Totals:' | tail -1)
  if [ -z "$totals" ]; then echo "$t: no Totals line (rc=$rc)" >&2; failed=$((failed+1)); continue; fi
  p=$(sed -E 's/.* ([0-9]+) passed.*/\1/' <<<"$totals"); f=$(sed -E 's/.* ([0-9]+) failed.*/\1/' <<<"$totals"); s=$(sed -E 's/.* ([0-9]+) skipped.*/\1/' <<<"$totals")
  passed=$((passed+p)); failed=$((failed+f)); skipped=$((skipped+s))
  if [ "$rc" -ne 0 ] && [ "$f" -eq 0 ]; then echo "$t exited $rc" >&2; failed=$((failed+1)); fi
  if [ "$p" -eq 0 ]; then echo "$t: no test passed" >&2; failed=$((failed+1)); fi
done
emit_ctrf "qttest" "$passed" "$failed" "$skipped"
