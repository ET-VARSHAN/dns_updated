#!/bin/bash
# ============================================================================
# scripts/smoke_test.sh - fast black-box smoke test for the DNS Resolution
# System.
#
# Distinct from the other test layers in this project:
#   - tests/test_unit.c         (unit tests)        -> one module at a time
#   - tests/test_integration.c  (integration tests) -> several real modules
#                                                       wired together
#   - scripts/smoke_test.sh (THIS FILE)              -> drives the actual
#                                compiled dns_system binary from the
#                                outside, exactly as a user would run it
#
# It pipes input covering a representative slice of every menu option
# (including the hidden option 77, the multi-threaded concurrency
# benchmark) into ./dns_system, then greps the captured output for the
# markers each option is expected to print.
#
# Usage (from the project root):
#   chmod +x scripts/smoke_test.sh   (first time only)
#   ./scripts/smoke_test.sh
#
# Exit code: 0 if every check passed, 1 if any check failed.
# ============================================================================
set -u

BINARY=./dns_system
OUT=$(mktemp)
FAIL=0

pass() { echo "  [PASS] $1"; }
fail() { echo "  [FAIL] $1"; FAIL=1; }

check_contains() {
    local desc="$1" marker="$2"
    if grep -qF "$marker" "$OUT"; then
        pass "$desc"
    else
        fail "$desc (expected to see: \"$marker\")"
    fi
}

echo "==================================================================="
echo " Smoke test: DNS Resolution System ($BINARY)"
echo "==================================================================="

if [ ! -x "$BINARY" ]; then
    echo "  [FAIL] $BINARY not found or not executable - run 'make' first."
    rm -f "$OUT"
    exit 1
fi

# Drive one pass through a representative slice of menu options:
#   1  resolve a seeded domain                -> CACHE MISS -> RESOLVED
#   1  resolve it again                       -> CACHE HIT
#   2  add a new record                       -> insertion confirmation
#   1  resolve that new domain                -> CACHE MISS -> RESOLVED
#   1  resolve it again                       -> CACHE HIT
#   4  list all records                       -> zone listing header
#   5  system statistics                      -> stats banner
#   7 -> 3  bulk-generate (small, fast)        -> bulk summary line
#   7 -> 2  batch-resolve demo walkthrough     -> demo banner
#   77      hidden concurrent benchmark        -> concurrent results banner
#   9       run built-in self-tests            -> ALL TESTS PASSED
#   0       exit                               -> clean goodbye, exit code 0
printf '1\ngoogle.com\n1\ngoogle.com\n2\nsmoketest.example\nA\n203.0.113.55\n\n300\n1\nsmoketest.example\n1\nsmoketest.example\n4\n5\n7\n3\n50\n7\n2\n77\n2\n100\n9\n0\n' | "$BINARY" > "$OUT" 2>&1
EXIT_CODE=$?

echo ""
echo "--- Output checks -------------------------------------------------"
check_contains "startup banner printed"                  "DNS RESOLUTION SYSTEM"
check_contains "option 1: resolve seeded domain (miss)"  "[CACHE MISS -> RESOLVED] google.com"
check_contains "option 1 again: cache hit on seeded"     "[CACHE HIT] google.com"
check_contains "option 2: new record inserted"           "Record for 'smoketest.example' inserted/updated successfully"
check_contains "option 1: resolve new domain (miss)"     "[CACHE MISS -> RESOLVED] smoketest.example"
check_contains "option 1 again: cache hit on new record" "[CACHE HIT] smoketest.example"
check_contains "option 4: zone listing header"           "ZONE"
check_contains "option 5: hash table statistics banner"  "HASH TABLE STATISTICS"
check_contains "option 5: bucket distribution banner"    "BUCKET DISTRIBUTION"
check_contains "option 5: resolver cache banner"         "RESOLVER CACHE"
check_contains "option 7->3: bulk generation summary"    "[BULK] Generated and inserted 50"
check_contains "option 7->2: demo walkthrough banner"    "[DEMO] Resolving"
check_contains "option 77: concurrent benchmark banner"  "CONCURRENT BENCHMARK RESULTS"
check_contains "option 9: built-in self-tests pass"      "ALL TESTS PASSED"
check_contains "exit: zone data auto-saved"               "were saved to 'data/dns_records_data.txt'"
check_contains "clean shutdown message"                  "Shutting down DNS resolution system. Goodbye!"

echo ""
echo "--- Process checks --------------------------------------------------"
if [ "$EXIT_CODE" -eq 0 ]; then
    pass "process exited with status 0"
else
    fail "process exited with status $EXIT_CODE (expected 0)"
fi

if grep -qiE "segmentation fault|core dumped|double free|glibc detected" "$OUT"; then
    fail "output contains a crash/corruption marker"
else
    pass "no crash / memory-corruption markers in output"
fi

echo ""
echo "==================================================================="
if [ "$FAIL" -eq 0 ]; then
    echo " SMOKE TEST: ALL CHECKS PASSED"
    echo "==================================================================="
    rm -f "$OUT"
    exit 0
else
    echo " SMOKE TEST: ONE OR MORE CHECKS FAILED - see [FAIL] lines above."
    echo " Full captured output left at: $OUT"
    echo "==================================================================="
    exit 1
fi
