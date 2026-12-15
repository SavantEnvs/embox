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

# 1) Upstream's own unit suite: the x86/test/units image build.sh built (as upstream CI does). Its
#    embox.test.* modules run at boot; each suite logs "(test) running <pkg.name>", and a failing
#    case logs "failure at <file>:<line>" / "testing ...: n/m failures". Like upstream's
#    scripts/continuous/run.sh, the boot must reach the tish prompt and print no fail/assert/panic.
#    EXPECTED_SUITES is the number of suites the image runs; suites that never ran count as failed.
#    No suite is excluded here (upstream's own FIXME-commented modules in mods.conf stay off).
EXPECTED_SUITES=157
kernel="$SRC/build/base/bin/embox"
u_passed=0; u_failed=0
if [ ! -s "$kernel" ]; then
  echo "missing $kernel (run mayhem/build.sh first)" >&2
  u_failed=$EXPECTED_SUITES
else
  serial=$(mktemp "${TMPDIR:-/tmp}/embox-units.XXXXXX")
  qemu-system-i386 -kernel "$kernel" -m 256 -display none -no-reboot -nic none \
    -serial "file:$serial" &
  qpid=$!
  for _ in $(seq 1 600); do
    grep -q 'root@embox' "$serial" && break
    kill -0 "$qpid" 2>/dev/null || break
    sleep 0.5
  done
  kill "$qpid" 2>/dev/null; wait "$qpid" 2>/dev/null
  log=$(tr -d '\r' < "$serial"); rm -f "$serial"
  echo "$log"
  res=$(awk '
    /\(test\) running / { cur = $NF; ran[cur] = 1; order[++n] = cur; next }
    /failure at / || /failures$/ || /fixture .* failed/ || /test_assert failed/ { if (cur != "") bad[cur] = 1 }
    /[Pp]anic/ || /[Aa]ssert/ { boom = 1 }
    /root@embox/ { prompt = 1 }
    END {
      p = 0; f = 0
      for (i = 1; i <= n; i++) { s = order[i]; if (s in bad) { f++; print "FAIL-SUITE " s > "/dev/stderr" } else p++ }
      if (n > 0 && (boom || !prompt) && !(order[n] in bad)) { p--; f++; print "FAIL-SUITE " order[n] " (boot did not finish cleanly)" > "/dev/stderr" }
      print p, f, n
    }' <<<"$log")
  read -r u_passed u_failed u_ran <<<"$res"
  : "${u_passed:=0}" "${u_failed:=0}" "${u_ran:=0}"
  echo "embox units: ran $u_ran suites, $u_passed passed, $u_failed failed (expected $EXPECTED_SUITES)"
  [ "$u_ran" -lt "$EXPECTED_SUITES" ] && u_failed=$(( u_failed + EXPECTED_SUITES - u_ran ))
fi

# 2) Extra checks: embox parser selftest that build.sh compiled with normal flags (mayhem/selftest/selftest.c):
# each check feeds a known input (PNG/BMP/cpio/HTTP/SNMP/BOOTP) through the public entry point and
# asserts the decoded values. EXPECTED is the number of checks; fewer lines means the runner broke.
EXPECTED=25
runner="$SRC/mayhem/out/embox_selftest"
if [ ! -x "$runner" ]; then
  echo "missing $runner (run mayhem/build.sh first)" >&2
  emit_ctrf "embox-units+selftest" "$u_passed" $(( u_failed + 1 )) 0
  exit 1
fi
out=$("$runner" 2>&1); rc=$?
echo "$out"
passed=$(grep -c '^PASS ' <<<"$out")
failed=$(grep -c '^FAIL ' <<<"$out")
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
[ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1
emit_ctrf "embox-units+selftest" $(( u_passed + passed )) $(( u_failed + failed )) 0
