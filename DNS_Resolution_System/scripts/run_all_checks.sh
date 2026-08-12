#!/bin/bash
# ============================================================================
# scripts/run_all_checks.sh - one-click runner for the project's QA checks
#
# Usage (from the project root):
#   chmod +x scripts/run_all_checks.sh   (first time only)
#   ./scripts/run_all_checks.sh
#
# Each check is also runnable on its own via make (from the project root):
#   make misra          1. GCC MISRA-oriented static analysis
#   make cppcheck        2. cppcheck static analysis        (if installed)
#   make valgrind         3. Valgrind memory analysis        (if installed)
#   make smoke              4. Smoke testing (black-box)
#   make test                 5. Unit testing
#   make integration            6. Integration testing
#   make coverage                  7. Code coverage report (gcov)
#   make helgrind                     Thread-race analysis   (if installed)
#   make optimize                        -O0 vs -O2 timing comparison
#   make check                              runs the full build + core checks
#
# cppcheck / valgrind / helgrind are skipped automatically if not installed
# on this machine - install them (e.g. `apt install cppcheck valgrind`) and
# re-run this script, or run the individual `make` target, to include them.
# ============================================================================
set -e

echo "==================================================================="
echo " Building dns_system ..."
echo "==================================================================="
make clean >/dev/null 2>&1 || true
make

STEP=1
TOTAL=7
run_check () {
    local name="$1" target="$2"
    echo ""
    echo "==================================================================="
    echo " Check $STEP/$TOTAL: $name"
    echo "==================================================================="
    if make "$target"; then
        echo " -> $name: PASS"
    else
        echo " -> $name: FAILED (see output above)"
        exit 1
    fi
    STEP=$((STEP + 1))
}

skip_check () {
    local name="$1" reason="$2"
    echo ""
    echo "==================================================================="
    echo " Check $STEP/$TOTAL: $name"
    echo "==================================================================="
    echo " $reason"
    STEP=$((STEP + 1))
}

run_check "GCC MISRA-oriented analysis" misra

if command -v cppcheck >/dev/null 2>&1; then
    run_check "cppcheck static analysis" cppcheck
else
    skip_check "cppcheck static analysis" \
        "cppcheck not found on this machine - install it and re-run 'make cppcheck'."
fi

if command -v valgrind >/dev/null 2>&1; then
    run_check "Valgrind memory analysis" valgrind
else
    skip_check "Valgrind memory analysis" \
        "valgrind not found on this machine - install it and re-run 'make valgrind'."
fi

run_check "Smoke testing"       smoke
run_check "Unit testing"        test
run_check "Integration testing" integration
run_check "Code coverage (gcov)" coverage

echo ""
echo "==================================================================="
echo " ALL AVAILABLE CHECKS COMPLETE."
echo " To run the interactive program:      ./dns_system   (or: make run)"
echo " To run the thread-race pass:         make helgrind   (needs valgrind)"
echo " To compare -O0 vs -O2 performance:   make optimize"
echo "==================================================================="
