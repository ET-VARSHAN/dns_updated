# ============================================================================
#  MODULE 10: DEPLOYMENT & PROJECT CLOSURE MODULE
#  Makefile - builds every module, and exposes each QA check as its own
#  named target so any one of them can be run on its own:
#
#      make misra         1. GCC MISRA-oriented static analysis
#      make cppcheck       2. cppcheck static analysis        (needs cppcheck)
#      make valgrind        3. Valgrind memory analysis        (needs valgrind)
#      make smoke              4. Smoke testing (black-box)
#      make test                 5. Unit testing
#      make integration            6. Integration testing (cross-module)
#      make coverage                  7. Code coverage report (gcov)
#      make helgrind                     Thread-race analysis (needs valgrind)
#      make optimize                        -O0 vs -O2 benchmark comparison
#      make check                              build + misra + smoke + test +
#                                               integration (the checks that
#                                               need no extra tools installed)
# ============================================================================

CC      = gcc
CFLAGS  = -O2 -Wall -Wextra -Iinclude -pthread
SRC     = $(wildcard src/*.c)
TARGET  = dns_system

# Sources needed by the standalone UNIT test binary (tests/test_unit.c) -
# the subset of modules it exercises directly, without main.c/ui.c.
UNIT_TEST_SRC = src/dns_types.c src/hash_table.c src/dns_cache.c \
                src/validation.c src/collision_handling.c src/logger.c

# Sources needed by the standalone INTEGRATION test binary
# (tests/test_integration.c) - adds resolver.c, file_storage.c, and the
# concurrency.c module so real cross-module workflows can be driven,
# without main.c/ui.c (no interactive menu needed for these tests).
INTEGRATION_TEST_SRC = src/dns_types.c src/hash_table.c src/dns_cache.c \
                       src/collision_handling.c src/logger.c src/resolver.c \
                       src/file_storage.c src/concurrency.c

# Strict, "MISRA-oriented" GCC warning set. This is not a substitute for a
# licensed MISRA C:2012 checker (the rule TEXT is copyrighted and not
# bundled with any free tool) - it's a practical proxy built from GCC
# warnings that catch the same categories of defect MISRA cares about:
# implicit/unsafe conversions (Rule 10.x), shadowed identifiers (Rule 5.3),
# non-const-correct pointers (Rule 11.8), missing prototypes / old-style
# definitions (Rule 8.2), switch statements that don't handle every
# enumerator explicitly (Rule 16.1/16.3), float equality comparisons
# (Rule 14.4), and undefined-macro use in #if (Directive 4.10).
MISRA_FLAGS = -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
              -Wsign-conversion -Wcast-qual -Wcast-align -Wstrict-prototypes \
              -Wold-style-definition -Wmissing-prototypes -Wswitch-enum \
              -Wswitch-default -Wundef -Wfloat-equal -Wpointer-arith \
              -Wwrite-strings -Werror

.PHONY: all clean run misra cppcheck valgrind helgrind smoke test integration coverage optimize check

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

run: $(TARGET)
	./$(TARGET)

# ---- 1. GCC MISRA-oriented analysis ----------------------------------------
# -Werror means this target FAILS the build (non-zero exit) if a single one
# of these warnings appears, so "no output = clean" the same way the other
# checks report clean.
misra:
	@echo "==================================================================="
	@echo " 1. GCC MISRA-oriented analysis (strict warnings-as-errors build)"
	@echo "==================================================================="
	@mkdir -p .misra_obj
	@for f in $(SRC); do \
		echo "  checking $$f ..."; \
		$(CC) $(MISRA_FLAGS) -pthread -Iinclude -c "$$f" -o .misra_obj/$$(basename $$f).o || exit 1; \
	done
	@rm -rf .misra_obj
	@echo "  PASS - 0 MISRA-oriented warnings across $(words $(SRC)) files."

# ---- 2. cppcheck static analysis -------------------------------------------
# --error-exitcode=1 --suppress=normalCheckLevelMaxBranches only fails the build on genuine error/warning findings.
# The two suppressions below are deliberate, not swept under the rug:
#   missingIncludeSystem  - cppcheck can't always find system headers
#                            outside its own bundled set; irrelevant to code
#                            correctness (documented in docs/QA_REPORT.md).
#   constVariablePointer / constParameterPointer
#                          - cosmetic "could be const" suggestions on
#                            DNSRecord* locals/params; reviewed and left
#                            as-is, see docs/QA_REPORT.md.
cppcheck:
	@echo "==================================================================="
	@echo " 2. cppcheck static analysis"
	@echo "==================================================================="
	cppcheck --inline-suppr --enable=warning,style,performance,portability --std=c11 --inconclusive --error-exitcode=1 --suppress=normalCheckLevelMaxBranches \
		--suppress=missingIncludeSystem \
		--suppress=constVariablePointer \
		--suppress=constParameterPointer \
		-I include src/ tests/

# ---- 3. Valgrind memory analysis -------------------------------------------
# Non-interactive sample session driving the real compiled program,
# including the hidden multi-threaded option (77). --error-exitcode=1 --suppress=normalCheckLevelMaxBranches makes
# this target fail the build the moment Valgrind reports ANY error.
valgrind: $(TARGET)
	@echo "==================================================================="
	@echo " 3. Valgrind memory analysis"
	@echo "==================================================================="
	printf "1\ngoogle.com\n77\n2\n200\n0\n" | \
		valgrind --leak-check=full --show-leak-kinds=all --error-exitcode=1 ./$(TARGET)

# Thread-race analysis (bonus target, uses the same hidden option 77)
helgrind: $(TARGET)
	printf "77\n4\n500\n0\n" | valgrind --tool=helgrind --error-exitcode=1 ./$(TARGET)

# ---- 4. Smoke testing -------------------------------------------------------
smoke: $(TARGET)
	@echo "==================================================================="
	@echo " 4. Smoke testing (black-box, drives the real compiled binary)"
	@echo "==================================================================="
	chmod +x scripts/smoke_test.sh
	./scripts/smoke_test.sh

# ---- 5. Unit testing --------------------------------------------------------
test: test_unit
	@echo "==================================================================="
	@echo " 5. Unit testing"
	@echo "==================================================================="
	./test_unit

test_unit: tests/test_unit.c tests/test_framework.h $(UNIT_TEST_SRC)
	$(CC) -O0 -g -Wall -Wextra -Iinclude -Itests -pthread -o test_unit tests/test_unit.c $(UNIT_TEST_SRC) -lpthread

# ---- 6. Integration testing (cross-module workflows) -----------------------
integration: test_integration
	@echo "==================================================================="
	@echo " 6. Integration testing (cross-module workflows)"
	@echo "==================================================================="
	./test_integration

test_integration: tests/test_integration.c tests/test_framework.h $(INTEGRATION_TEST_SRC)
	$(CC) -O0 -g -Wall -Wextra -Iinclude -Itests -pthread -o test_integration tests/test_integration.c $(INTEGRATION_TEST_SRC) -lpthread

# ---- 7. Code coverage (gcov) ------------------------------------------------
# Compiles every source file the tests exercise into coverage_data/ with
# --coverage instrumentation (as individual .o files, so gcov can match
# each .gcno/.gcda pair back to its .c file by name), links the unit +
# integration test binaries against those objects, runs both binaries, and
# summarizes per-file line coverage with gcov.
COVERAGE_SRC = $(sort $(UNIT_TEST_SRC) $(INTEGRATION_TEST_SRC))
coverage:
	@echo "==================================================================="
	@echo " 7. Code coverage (gcov) - unit + integration tests, instrumented"
	@echo "==================================================================="
	@rm -rf coverage_data && mkdir -p coverage_data
	@for f in $(COVERAGE_SRC); do \
		$(CC) -O0 -g --coverage -Wall -Wextra -Iinclude -pthread -c "$$f" -o coverage_data/$$(basename $$f .c).o; \
	done
	$(CC) -O0 -g --coverage -Iinclude -Itests -pthread -o coverage_data/test_unit_cov \
		tests/test_unit.c $(patsubst %,coverage_data/%.o,$(notdir $(basename $(UNIT_TEST_SRC)))) -lpthread
	$(CC) -O0 -g --coverage -Iinclude -Itests -pthread -o coverage_data/test_integration_cov \
		tests/test_integration.c $(patsubst %,coverage_data/%.o,$(notdir $(basename $(INTEGRATION_TEST_SRC)))) -lpthread
	@( cd coverage_data && ./test_unit_cov > /dev/null && ./test_integration_cov > /dev/null )
	@echo ""
	@echo "--- Per-file coverage summary --------------------------------------"
	@gcov -o coverage_data $(COVERAGE_SRC) 2>/dev/null | grep -E "File|Lines executed"
	@mv -f *.gcov coverage_data/ 2>/dev/null || true
	@echo ""
	@echo " Detailed .gcov annotated source left in coverage_data/"

# ---- Optimization check: -O0 (unoptimized) vs -O2 (optimized) benchmark ---
# Builds two versions of the program's core lookup path and times the same
# benchmark against both, to give concrete, presentable evidence of what
# compiler optimization buys the O(1) hash-table design.
optimize:
	@echo "==================================================================="
	@echo " Code optimization check: -O0 vs -O2 benchmark comparison"
	@echo "==================================================================="
	@$(CC) -O0 -Wall -Iinclude -pthread -o dns_system_O0 $(SRC)
	@$(CC) -O2 -Wall -Iinclude -pthread -o dns_system_O2 $(SRC)
	@echo ""
	@echo "--- Unoptimized build (-O0) ----------------------------------------"
	@printf "8\n50000\n0\n" | ./dns_system_O0 | grep -E "Average time|Lookups per second"
	@echo ""
	@echo "--- Optimized build (-O2) -------------------------------------------"
	@printf "8\n50000\n0\n" | ./dns_system_O2 | grep -E "Average time|Lookups per second"
	@echo ""
	@echo " (The shipped $(TARGET) binary is already built with -O2 by default.)"
	@rm -f dns_system_O0 dns_system_O2

# ---- Everything that needs no extra tools installed -------------------------
check: all misra smoke test integration
	@echo ""
	@echo "==================================================================="
	@echo " CORE CHECKS PASSED:"
	@echo "   1. GCC MISRA-oriented analysis .... PASS"
	@echo "   4. Smoke testing ................... PASS"
	@echo "   5. Unit testing ..................... PASS"
	@echo "   6. Integration testing .............. PASS"
	@echo "   Run 'make cppcheck' / 'make valgrind' / 'make helgrind' too if"
	@echo "   those tools are installed on this machine."
	@echo "==================================================================="

clean:
	rm -rf $(TARGET) test_unit test_integration dns_system_O0 dns_system_O2 \
		*.log *.txt *.gcda *.gcno *.gcov coverage_data .misra_obj \
		test_integration_zone.tmp.txt
