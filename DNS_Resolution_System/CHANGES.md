# Changes made in this pass

Starting point: your original 11-module project (already a strong
design - dynamic hash table, TTL+LRU cache, collision reporting, pthread
concurrency benchmark, file persistence, logging, and a self-test suite).
The changes below are restructuring/polish and QA, not a rewrite.

## Structure
- Reorganized into `src/`, `include/`, `tests/`, `scripts/`, `data/`,
  `docs/` (previously tests and scripts sat in the project root).
- Test suites moved to `tests/test_unit.c` (was `test_dns.c`) and
  `tests/test_integration.c`, and **rewritten to remove the CUnit
  dependency** - they now use a small header-only framework
  (`tests/test_framework.h`), so the whole project builds with nothing
  but `gcc`, no extra libraries to install before a demo.

## Menu
- Reduced from 16 flat options to **9 + Exit**, with two small
  sub-menus (Save/Load; Demo & test data tools) instead of a long list.
- The multi-threaded concurrency benchmark is no longer printed on the
  menu, per request - it's reachable via a hidden option (**77**). The
  `concurrency.c` module and its pthread code are completely unchanged;
  only the printed menu line was removed (`ui_print_menu()` in `ui.c`).

## Data & presentation
- All generated output now lives under `data/`, separate from the
  source:
  - `data/dns_records_data.txt` - every domain/IP record, plain text,
    auto-saved on exit (also previously named `zone_data.csv` at the
    project root).
  - `data/session_report.txt` - new: a short, timestamped end-of-run
    summary, meant to be opened and shown directly.
  - `data/dns_system.log` - the detailed timestamped log (unchanged
    format, moved into `data/`).

## Testing & QA
- Added `make coverage` (gcov line-coverage report, was missing before).
- Added `make optimize` (-O0 vs -O2 benchmark comparison, concrete
  evidence of the optimization check).
- Updated `scripts/smoke_test.sh` and the Makefile's `valgrind` /
  `helgrind` targets for the new menu numbering.
- `docs/QA_REPORT.md` records the actual results of every check that was
  run in this build environment, and exact commands for the two checks
  (cppcheck, valgrind/helgrind) that need to be run on a machine with
  those tools installed.

## Unchanged
- All 11 modules' core logic (hashing, resizing, LRU/TTL cache,
  collision analysis, validation, file format, logging format, resolver
  simulation, and the pthread concurrency module) is untouched.
