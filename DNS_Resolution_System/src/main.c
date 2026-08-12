/* ============================================================================
 *  MODULE 10: DEPLOYMENT & PROJECT CLOSURE MODULE
 *  File: main.c
 *
 *  PROJECT TITLE:
 *      DNS Resolution System using Hash Table-Based Fast Lookup
 *
 *  This is the final integration point: it wires together every module
 *  (1-11) into one running program, initializes logging, seeds the
 *  authoritative zone table, and drives the interactive menu loop until
 *  the user exits, at which point everything is cleanly shut down,
 *  the current records are auto-saved for easy review, and a short
 *  session report is written to disk.
 *
 *  COMPILE:  make            (see Makefile - builds every module)
 *  RUN:      ./dns_system
 *
 *  NOTE ON HIDDEN OPTIONS (7, 8, 9, 77): the on-screen menu (ui_print_menu,
 *  in ui.c) intentionally lists only the core DNS operations (1-6) plus
 *  Exit (0), to keep the menu short and focused for day-to-day use / a
 *  live demo. The demo & test tools, performance benchmark, automated
 *  self-tests, and multi-threaded concurrency benchmark are all fully
 *  built and untouched - they are simply reached through option numbers
 *  that are not printed on screen (7, 8, 9, 77) instead of being removed.
 *  They are still exercised automatically by the unit/integration test
 *  suites and by `make valgrind` / `make helgrind`.
 * ==========================================================================*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../include/dns_types.h"
#include "../include/hash_table.h"
#include "../include/collision_handling.h"
#include "../include/dns_cache.h"
#include "../include/file_storage.h"
#include "../include/logger.h"
#include "../include/validation.h"
#include "../include/ui.h"
#include "../include/resolver.h"
#include "../include/concurrency.h"

/* Writes a short, presentation-friendly summary of the session to
 * data/session_report.txt - separate from the noisy line-by-line log,
 * this is the one file meant to be opened and shown directly.           */
static void write_session_report(HashTable *ht, DNSCache *cache) {
    FILE *fp = fopen(SESSION_REPORT_FILE, "w");
    if (!fp) return;

    char ts[32];
    current_timestamp(ts, sizeof(ts));

    double hit_ratio = (cache->hits + cache->misses) > 0
        ? (100.0 * (double)cache->hits / (double)(cache->hits + cache->misses))
        : 0.0;

    fprintf(fp, "DNS Resolution System - Session Report\n");
    fprintf(fp, "Generated: %s\n", ts);
    fprintf(fp, "----------------------------------------------------------\n");
    fprintf(fp, "Zone records stored        : %d\n", ht->count);
    fprintf(fp, "Hash table buckets         : %d\n", ht->capacity);
    fprintf(fp, "Total insertions (session) : %ld\n", ht->total_insertions);
    fprintf(fp, "Total lookups (session)    : %ld\n", ht->total_lookups);
    fprintf(fp, "Total collisions (session) : %ld\n", ht->total_collisions);
    fprintf(fp, "Resolver cache hits        : %ld\n", cache->hits);
    fprintf(fp, "Resolver cache misses      : %ld\n", cache->misses);
    fprintf(fp, "Resolver cache hit ratio   : %.2f%%\n", hit_ratio);
    fprintf(fp, "Zone/IP data file          : %s\n", ZONE_FILE_DEFAULT);
    fprintf(fp, "Detailed log file          : %s\n", LOG_FILE_DEFAULT);
    fprintf(fp, "----------------------------------------------------------\n");

    fclose(fp);
}

int main(void) {
    srand((unsigned int)time(NULL));
    ensure_data_dir();
    log_init(LOG_FILE_DEFAULT, LOG_INFO);

    ui_print_banner();

    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    DNSCache  *cache = cache_create(CACHE_CAPACITY);

    seed_records(&ht);

    int choice = -1;
    char input[32];

    while (choice != 0) {
        ui_print_menu();
        safe_read_line(input, sizeof(input));
        choice = atoi(input);

        switch (choice) {
            case 1:
                ui_resolve_interactive(&ht, cache);
                break;
            case 2:
                ui_add_record_interactive(&ht);
                break;
            case 3:
                ui_delete_record_interactive(ht);
                break;
            case 4:
                ui_print_all_records(ht);
                break;
            case 5:
                ui_show_statistics(ht, cache);
                break;
            case 6:
                ui_file_menu(&ht);
                break;
            case 7:
                ui_demo_menu(&ht, cache);
                break;
            case 8: {
                char n_str[16];
                printf("How many random lookups for the benchmark? (default %d): ",
                       BENCHMARK_DEFAULT_N);
                safe_read_line(n_str, sizeof(n_str));
                int n = atoi(n_str);
                if (n <= 0) n = BENCHMARK_DEFAULT_N;
                run_benchmark(ht, n);
                break;
            }
            case 9:
                run_self_tests();
                break;
            case 77: {
                /* Hidden option: multi-threaded concurrency benchmark.
                 * See the note at the top of this file.                */
                char t_str[16], n_str[16];
                printf("How many worker threads? (default %d): ", DEFAULT_THREAD_COUNT);
                safe_read_line(t_str, sizeof(t_str));
                int threads = atoi(t_str);
                if (threads <= 0) threads = DEFAULT_THREAD_COUNT;
                printf("How many lookups per thread? (default %d): ",
                       BENCHMARK_DEFAULT_N / DEFAULT_THREAD_COUNT);
                safe_read_line(n_str, sizeof(n_str));
                int per_thread = atoi(n_str);
                if (per_thread <= 0) per_thread = BENCHMARK_DEFAULT_N / DEFAULT_THREAD_COUNT;
                run_concurrent_benchmark(ht, cache, threads, per_thread);
                break;
            }
            case 0:
                file_storage_save(ht, ZONE_FILE_DEFAULT);
                write_session_report(ht, cache);
                printf("\nAll current records (with IP addresses) were saved to '%s'.\n",
                       ZONE_FILE_DEFAULT);
                printf("A short session summary was saved to '%s'.\n", SESSION_REPORT_FILE);
                printf("Shutting down DNS resolution system. Goodbye!\n");
                break;
            default:
                printf("Invalid option. Please choose a number from the menu.\n");
        }
    }

    ht_free(ht);
    cache_free(cache);
    log_close();
    return 0;
}
