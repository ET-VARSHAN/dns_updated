# DNS Resolution System using Hash Table-Based Fast Lookup

A C project that simulates real-world DNS infrastructure (BIND, Google
Public DNS, Cloudflare DNS, CDN load-balancing, browser resolver caches)
using a hand-built, dynamically-resizing hash table for domain -> IP
lookups, backed by a TTL + LRU resolver cache.

## Project structure

```
DNS_Resolution_System/
├── src/            11 source modules (see "Module map" below)
├── include/        matching header files
├── tests/           unit + integration tests (no external library needed)
│   ├── test_framework.h
│   ├── test_unit.c
│   └── test_integration.c
├── scripts/
│   ├── smoke_test.sh       black-box test of the compiled binary
│   └── run_all_checks.sh   one-click runner for every QA check
├── data/            generated at runtime - see "Where your data goes"
├── docs/
│   └── QA_REPORT.md   full results of every check, run in this build
├── Makefile
└── README.md   (this file)
```

## Module map

| # | Module                  | Files                                      |
|---|--------------------------|---------------------------------------------|
| 1 | User Interface           | `src/ui.c`, `include/ui.h`                  |
| 2 | DNS Record Management     | `src/dns_types.c`, `include/dns_types.h`   |
| 3 | Hash Table                | `src/hash_table.c`, `include/hash_table.h` |
| 4 | Collision Handling         | `src/collision_handling.c` / `.h`         |
| 5 | DNS Cache (TTL + LRU)       | `src/dns_cache.c`, `include/dns_cache.h` |
| 6 | File Storage                 | `src/file_storage.c` / `.h`             |
| 7 | Logging                        | `src/logger.c`, `include/logger.h`   |
| 8 | Testing & Validation             | `src/validation.c` / `.h`, `tests/` |
| 9 | *(reserved / bulk & benchmark helpers live in resolver.c)* | |
| 10| Resolver / Deployment              | `src/resolver.c`, `src/main.c`  |
| 11| Concurrency (pthreads)                | `src/concurrency.c` / `.h`  |

## Build & run

```bash
make            # builds ./dns_system
./dns_system    # or: make run
```

## The menu

The on-screen menu is deliberately short (9 options + Exit) so it is easy
to demo live:

```
  1. Resolve a domain
  2. Add / update a DNS record
  3. Delete a DNS record
  4. List all zone records
  5. View system statistics (table, collisions, cache)
  6. Save / load zone data file
  7. Demo & test data tools
  8. Run performance benchmark
  9. Run automated self-tests
  0. Exit
```

Options 6 and 7 open a small one-line sub-menu (save/load; reseed demo
data / batch-resolve walkthrough / bulk-generate / purge cache) instead of
listing every action on the main screen.

**About the multi-threaded benchmark:** Module 11 (`concurrency.c`) is a
complete pthread-based benchmark that hammers the hash table and cache
with several worker threads at once. It is fully built, linked, and
covered by the integration tests and by `make valgrind` / `make helgrind`
- it is simply not printed on the main menu, to keep the screen simple.
It is still reachable by typing the hidden option number **77** at the
menu prompt. Nothing in `concurrency.c`, `hash_table.c`, or `dns_cache.c`
was changed or removed - only the printed menu line was taken out
(`ui_print_menu()` in `src/ui.c`).

## Where your data goes

Everything generated at runtime lives under `data/`, kept separate from
the source code so it is easy to open and show:

| File                             | What's in it                                            |
|-----------------------------------|-----------------------------------------------------------|
| `data/dns_records_data.txt`       | Every domain -> IP record currently in the zone table (auto-saved on exit, and any time you use menu option 6). Plain CSV text: `domain,type,ttl,ip1,ip2,ip3,ip4`. |
| `data/session_report.txt`         | A short, timestamped end-of-run summary (record count, cache hit ratio, lookup/collision totals) - the one file meant to be opened and shown directly. |
| `data/dns_system.log`             | Full timestamped, leveled log of everything the program did (`[YYYY-MM-DD HH:MM:SS] [LEVEL] message`) - the detailed trail behind the summary. |

## Running the requested QA checks

All ten checks below can be run individually or together.

```bash
./scripts/run_all_checks.sh     # everything, in order, skips tools you don't have installed
# or, one at a time:
make misra          # 1. GCC MISRA-oriented static analysis (strict warnings-as-errors)
make cppcheck        # 2. cppcheck static analysis          (needs: apt install cppcheck)
make valgrind         # 3. Valgrind memory analysis           (needs: apt install valgrind)
make smoke               # 4. Smoke testing (black-box, drives the real binary)
make test                  # 5. Unit testing
make integration              # 6. Integration testing (cross-module)
make coverage                    # 7. Code coverage report (gcov) + logging/timestamps (see data/)
make helgrind                       # 9. Thread-race analysis      (needs: apt install valgrind)
make optimize                          # 10. -O0 vs -O2 benchmark comparison
```

Item 8, "timestamp", isn't a separate `make` target - every log line and
the session report are timestamped automatically; see `data/` above.

`cppcheck`, `valgrind`, and `helgrind` need those tools installed on
whatever Linux machine you build on (`sudo apt install cppcheck valgrind`).
Everything else (`misra`, `smoke`, `test`, `integration`, `coverage`,
`optimize`) needs nothing beyond `gcc` and builds/runs anywhere.

See **`docs/QA_REPORT.md`** for the actual results of every check that
was run while preparing this project, including the two that couldn't be
run in the sandbox this was prepared in (no cppcheck/valgrind available,
no internet access to install them) and exactly what command to run to
get them yourself before presenting.

## Design notes worth knowing for a viva / presentation

- **O(1) average lookup**: `djb2_hash()` maps a domain name to a bucket
  index; the table auto-resizes (doubles capacity) once the load factor
  passes 0.75, keeping chains short as the table grows.
- **Thread safety**: `hash_table.c` and `dns_cache.c` each use an
  internal mutex so multiple threads can call `ht_insert` / `ht_lookup` /
  `cache_get` / `cache_put` concurrently without any locking in the
  caller - demonstrated by the hidden concurrent benchmark (option 77)
  and the pthread-based tests in `tests/test_unit.c`.
- **TTL + LRU cache**: mirrors how a real recursive resolver/browser
  cache behaves - entries expire on their TTL and the least-recently-used
  entry is evicted once the cache is full.
- **No external libraries required**: the test suites use a small
  header-only framework (`tests/test_framework.h`) instead of CUnit, so
  the whole project builds with nothing but `gcc` on any Linux machine.
