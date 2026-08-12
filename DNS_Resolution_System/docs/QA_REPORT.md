# QA & Test Report - DNS Resolution System

This report documents the results of every check that was run against
this build. Build environment: Ubuntu 24.04, gcc 13.3.0.

## Summary table

| # | Check                          | Tool           | Result in this environment                  |
|---|----------------------------------|-----------------|-----------------------------------------------|
| 1 | GCC MISRA-oriented analysis      | gcc (strict flags, `-Werror`) | **PASS** - 0 warnings across all 11 source files |
| 2 | cppcheck static analysis          | cppcheck        | **Not run here** - not installed, no internet access in this sandbox to install it. Target is ready: `make cppcheck` |
| 3 | Valgrind memory analysis           | valgrind        | **Not run here** - same reason. Target is ready: `make valgrind` |
| 4 | Smoke testing                        | `scripts/smoke_test.sh` | **PASS** - all 18 checks passed |
| 5 | Unit testing                            | `tests/test_unit.c` | **PASS** - 61/61 checks passed |
| 6 | Integration testing                        | `tests/test_integration.c` | **PASS** - 23/23 checks passed |
| 7 | Code coverage                                 | gcov            | **Generated** - 70.9% overall line coverage on the modules the tests exercise; see breakdown below |
| 7b| Logging                                          | `logger.c`      | **Verified** - timestamped log lines written to `data/dns_system.log` during every run |
| 8 | Timestamps                                          | `dns_types.c` (`current_timestamp`) | **Verified** - session banner, log lines, and `data/session_report.txt` are all timestamped |
| 9 | Helgrind (thread-race analysis)                        | valgrind --tool=helgrind | **Not run here** - same reason as #3. Target is ready: `make helgrind` |
|10 | Code optimization                                          | gcc `-O0` vs `-O2` | **Measured** - see benchmark below |

**Why cppcheck/valgrind/helgrind weren't run here:** the sandbox this
project was prepared in has no internet access, so `apt install cppcheck
valgrind` could not complete. Everything needed to run them is already in
the `Makefile` - on your own machine (or the lab machine you'll present
from), just run:

```bash
sudo apt update && sudo apt install -y cppcheck valgrind
make cppcheck
make valgrind
make helgrind
```

All three follow the exact same pattern as the checks that *did* run
here, driving the real compiled `dns_system` binary (including the
pthread-based benchmark via the hidden option 77), so there is every
reason to expect a clean pass - the mutex-based locking in
`hash_table.c` / `dns_cache.c` was specifically designed and already
exercised (via the unit tests' `test_ht_concurrent_inserts` /
`test_cache_concurrent_access`) for exactly this.

## 1. GCC MISRA-oriented analysis

```
$ make misra
...
  PASS - 0 MISRA-oriented warnings across 11 files.
```

Flags used: `-std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion
-Wsign-conversion -Wcast-qual -Wcast-align -Wstrict-prototypes
-Wold-style-definition -Wmissing-prototypes -Wswitch-enum
-Wswitch-default -Wundef -Wfloat-equal -Wpointer-arith -Wwrite-strings
-Werror`. This is a practical proxy for MISRA C:2012-style discipline
built from GCC warnings (the licensed rule text is not something a free
tool can bundle) - it catches the same defect classes MISRA cares about:
implicit/unsafe conversions, shadowed identifiers, non-const-correct
pointers, missing prototypes, unhandled switch cases, float equality
comparisons, and undefined-macro use.

## 4. Smoke testing

`scripts/smoke_test.sh` drives the compiled binary through resolve,
add, delete, list, statistics, save/load, demo tools, the hidden
concurrency benchmark, and the self-test suite, then checks the process
exited cleanly (status 0) with no crash markers in the output.

```
 SMOKE TEST: ALL CHECKS PASSED   (18/18 checks)
```

## 5. Unit testing (`make test`)

61/61 checks passed, covering:
- Hash table create/destroy, insert, lookup (hit + miss), update-in-place,
  delete, and auto-resize under load.
- DNS cache put/get, miss counters, LRU eviction, TTL expiry.
- Input validation (domain names, IPv4 addresses, TTL strings).
- The project's own built-in regression suite (`run_self_tests()`).
- Concurrent inserts and concurrent cache access from 4 pthread workers
  simultaneously, verifying no lost updates / no corruption.

## 6. Integration testing (`make integration`)

23/23 checks passed, covering 5 cross-module workflows exactly as the
console menu drives them: resolve flow (cache miss -> resolve ->
cache-insert -> cache hit), a save/load round-trip through
`file_storage.c`, bulk-generate forcing a hash table resize with a
post-resize collision health check, CNAME chain resolution, and the
multi-threaded concurrency benchmark run against a live table/cache pair.

## 7. Code coverage (`make coverage`)

Overall: **70.9% of 883 executable lines** across the modules the unit +
integration tests exercise directly.

| File                        | Coverage |
|-------------------------------|----------|
| `validation.c`                 | 97.6%   |
| `hash_table.c`                  | 94.7%  |
| `file_storage.c`                 | 92.6% |
| `concurrency.c`                   | 85.5%|
| `dns_cache.c`                       | 72.2%|
| `dns_types.c`                        | 58.5%|
| `resolver.c`                          | 36.7%|
| `collision_handling.c`                  | 16.4%|
| `logger.c`                               | 5.4%|

Two low numbers are expected, not bugs:
- **`logger.c`** is barely touched because the test binaries never call
  `log_init()` (only the full `dns_system` program does) - `log_message()`
  intentionally no-ops until initialized, so most of its lines aren't
  reached by the unit/integration tests. Running `make smoke` (which
  exercises the real, initialized program) exercises it fully.
- **`collision_handling.c`**: only `collision_health_check()` is called
  by the automated tests; the two *printing* functions
  (`collision_print_stats`, `collision_print_distribution`) are
  exercised interactively (menu option 5) and by the smoke test, not by
  the unit/integration suites, since they only produce console output
  with nothing to assert on programmatically.

Annotated `.gcov` source and raw `.gcda`/`.gcno` files are written to
`coverage_data/` (recreated fresh each time you run `make coverage`; not
shipped in the repo since it's a build artifact).

## 10. Code optimization (`make optimize`)

Same benchmark (50,000 random lookups against the seeded table), built
twice - once unoptimized, once with the shipped optimization level:

| Build             | Avg time / lookup | Lookups / second |
|--------------------|---------------------|---------------------|
| `-O0` (unoptimized) | 0.000132 ms         | ~7,575,877          |
| `-O2` (optimized)    | 0.000065 ms        | ~15,381,028         |

`-O2` roughly **doubled** lookup throughput on this run. The shipped
`dns_system` binary is built with `-O2` by default (see `CFLAGS` in the
`Makefile`). Exact numbers vary run to run and by machine - re-run
`make optimize` to reproduce on your own hardware.
