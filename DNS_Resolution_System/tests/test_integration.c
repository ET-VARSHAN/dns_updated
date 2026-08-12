/* ============================================================================
 *  MODULE 8: TESTING & VALIDATION MODULE
 *  File: tests/test_integration.c
 *
 *  Integration tests, as distinct from the unit tests in test_unit.c:
 *  test_unit.c exercises ONE module's internals at a time (in isolation).
 *  This file drives the real, public entry points of Module 10
 *  (resolver.c) and Module 11 (concurrency.c) exactly as main.c does, so
 *  each test exercises several modules wired together the same way the
 *  shipped program does:
 *
 *    IT-1  resolver + hash table + cache     (cache-miss -> resolve ->
 *                                              cache-insert -> cache-hit)
 *    IT-2  hash table + file storage          (save -> fresh table -> load)
 *    IT-3  resolver + hash table + collision  (bulk generate -> forces a
 *          handling                            resize -> health check)
 *    IT-4  dns_types + hash table + resolver  (CNAME chain resolution)
 *    IT-5  concurrency + hash table + cache   (multi-threaded benchmark
 *                                               run against a live table)
 *
 *  No external test library is required (see tests/test_framework.h).
 *
 *  Build:  make integration      Run: ./test_integration
 * ==========================================================================*/

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "test_framework.h"

#include "../include/dns_types.h"
#include "../include/hash_table.h"
#include "../include/dns_cache.h"
#include "../include/collision_handling.h"
#include "../include/file_storage.h"
#include "../include/resolver.h"
#include "../include/concurrency.h"
#include "../include/logger.h"

#define IT_TEMP_ZONE_FILE "test_integration_zone.tmp.txt"

/* -------------------------------------------------------------------------
 *  IT-1: Full resolution flow
 * ---------------------------------------------------------------------- */
static void test_it_resolve_flow(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    DNSCache *cache = cache_create(CACHE_CAPACITY);

    DNSRecord rec = make_record(REC_A, 120, "203.0.113.10", NULL, NULL, NULL);
    ht_insert(&ht, "integration-test.example", rec, 1);

    TF_ASSERT_NULL(cache_get(cache, "integration-test.example"));
    resolve_domain(&ht, cache, "integration-test.example", 0);
    DNSRecord *cached_after_first = cache_get(cache, "integration-test.example");
    TF_ASSERT_NOT_NULL(cached_after_first);
    if (cached_after_first) TF_ASSERT_STREQ(cached_after_first->ips[0], "203.0.113.10");

    long lookups_before = ht->total_lookups;
    resolve_domain(&ht, cache, "integration-test.example", 0);
    TF_ASSERT_EQ(ht->total_lookups, lookups_before); /* cache hit: no ht_lookup() call */

    resolve_domain(&ht, cache, "does-not-exist.example", 0);
    TF_ASSERT_NULL(cache_get(cache, "does-not-exist.example"));

    cache_free(cache);
    ht_free(ht);
}

/* -------------------------------------------------------------------------
 *  IT-2: Persistence round-trip
 * ---------------------------------------------------------------------- */
static void test_it_persistence_roundtrip(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    ht_insert(&ht, "persist-a.example", make_record(REC_A, 60, "192.0.2.1", NULL, NULL, NULL), 1);
    ht_insert(&ht, "persist-b.example", make_record(REC_AAAA, 60, "2001:db8::1", NULL, NULL, NULL), 1);
    ht_insert(&ht, "persist-c.example", make_record(REC_MX, 60, "mail.persist-c.example", NULL, NULL, NULL), 1);

    int written = file_storage_save(ht, IT_TEMP_ZONE_FILE);
    TF_ASSERT_EQ(written, 3);

    HashTable *fresh = ht_create(INITIAL_TABLE_SIZE);
    int loaded = file_storage_load(&fresh, IT_TEMP_ZONE_FILE);
    TF_ASSERT_EQ(loaded, 3);

    DNSRecord *a = ht_lookup(fresh, "persist-a.example", NULL);
    TF_ASSERT_NOT_NULL(a);
    if (a) TF_ASSERT_STREQ(a->ips[0], "192.0.2.1");

    DNSRecord *b = ht_lookup(fresh, "persist-b.example", NULL);
    TF_ASSERT_NOT_NULL(b);
    if (b) TF_ASSERT_EQ(b->type, REC_AAAA);

    ht_free(ht);
    ht_free(fresh);
    remove(IT_TEMP_ZONE_FILE);
}

/* -------------------------------------------------------------------------
 *  IT-3: Bulk generation forces a resize; collision diagnostics stay sane
 * ---------------------------------------------------------------------- */
static void test_it_bulk_resize_collision_health(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    int capacity_before = ht->capacity;

    bulk_generate_records(&ht, 500);

    TF_ASSERT_EQ(ht->count, 500);
    TF_ASSERT_TRUE(ht->capacity > capacity_before);
    TF_ASSERT_TRUE(collision_health_check(ht));
    TF_ASSERT_NOT_NULL(ht_lookup(ht, "host0.loadtest.net", NULL));
    TF_ASSERT_NOT_NULL(ht_lookup(ht, "host499.loadtest.net", NULL));

    ht_free(ht);
}

/* -------------------------------------------------------------------------
 *  IT-4: CNAME chain resolution
 * ---------------------------------------------------------------------- */
static void test_it_cname_chain(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    DNSCache *cache = cache_create(CACHE_CAPACITY);

    ht_insert(&ht, "target.example", make_record(REC_A, 300, "198.51.100.7", NULL, NULL, NULL), 1);
    ht_insert(&ht, "alias.example", make_record(REC_CNAME, 300, "target.example", NULL, NULL, NULL), 1);

    resolve_domain(&ht, cache, "alias.example", 0);

    DNSRecord *cached = cache_get(cache, "alias.example");
    TF_ASSERT_NOT_NULL(cached);
    if (cached) {
        TF_ASSERT_EQ(cached->type, REC_A);
        TF_ASSERT_STREQ(cached->ips[0], "198.51.100.7");
    }

    cache_free(cache);
    ht_free(ht);
}

/* -------------------------------------------------------------------------
 *  IT-5: Concurrent benchmark integration (pthread-based Module 11)
 * ---------------------------------------------------------------------- */
static void test_it_concurrent_benchmark(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    DNSCache *cache = cache_create(CACHE_CAPACITY);

    bulk_generate_records(&ht, 200);
    TF_ASSERT_EQ(cache->size, 0);

    run_concurrent_benchmark(ht, cache, 4, 300);

    TF_ASSERT_TRUE(cache->size > 0);
    TF_ASSERT_TRUE(cache->size <= cache->capacity);
    TF_ASSERT_EQ(ht->count, 200);

    cache_free(cache);
    ht_free(ht);
}

/* -------------------------------------------------------------------------
 *  IT-6: Collision-handling diagnostics (stats + distribution printouts)
 * ---------------------------------------------------------------------- */
static void test_it_collision_diagnostics(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    bulk_generate_records(&ht, 50);

    collision_print_stats(ht);
    collision_print_distribution(ht, 8);
    TF_ASSERT_TRUE(collision_health_check(ht));

    /* Also exercise the empty-table branch (avg_probes / load_factor = 0) */
    HashTable *empty_ht = ht_create(INITIAL_TABLE_SIZE);
    collision_print_stats(empty_ht);
    collision_print_distribution(empty_ht, 4);
    TF_ASSERT_TRUE(collision_health_check(empty_ht));

    ht_free(ht);
    ht_free(empty_ht);
}

/* -------------------------------------------------------------------------
 *  IT-7: seed_records + batch_resolve_demo (real-world style bootstrap)
 * ---------------------------------------------------------------------- */
static void test_it_seed_and_batch_demo(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    DNSCache *cache = cache_create(CACHE_CAPACITY);

    seed_records(&ht);
    TF_ASSERT_TRUE(ht->count > 0);
    TF_ASSERT_NOT_NULL(ht_lookup(ht, "google.com", NULL));

    batch_resolve_demo(&ht, cache);
    TF_ASSERT_NOT_NULL(cache_get(cache, "google.com"));

    cache_free(cache);
    ht_free(ht);
}

/* -------------------------------------------------------------------------
 *  IT-8: resolve_domain verbose branches (cache hit / miss / NXDOMAIN)
 * ---------------------------------------------------------------------- */
static void test_it_resolve_verbose_paths(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);
    DNSCache *cache = cache_create(CACHE_CAPACITY);

    ht_insert(&ht, "verbose.example", make_record(REC_A, 60, "203.0.113.99", NULL, NULL, NULL), 1);

    /* verbose cache-miss -> resolved (also drives simulate_recursive_walk) */
    resolve_domain(&ht, cache, "verbose.example", 1);
    TF_ASSERT_NOT_NULL(cache_get(cache, "verbose.example"));

    /* verbose cache-hit */
    resolve_domain(&ht, cache, "verbose.example", 1);

    /* verbose NXDOMAIN */
    resolve_domain(&ht, cache, "totally-unknown.example", 1);

    cache_free(cache);
    ht_free(ht);
}

/* -------------------------------------------------------------------------
 *  IT-9: run_benchmark (resolver.c performance path)
 * ---------------------------------------------------------------------- */
static void test_it_run_benchmark(void) {
    HashTable *ht = ht_create(INITIAL_TABLE_SIZE);

    /* Empty-table branch: must print a message and return without crashing */
    run_benchmark(ht, 100);

    bulk_generate_records(&ht, 100);
    run_benchmark(ht, 500);

    ht_free(ht);
}

/* -------------------------------------------------------------------------
 *  Driver
 * ---------------------------------------------------------------------- */
int main(void) {
    TF_BEGIN("INTEGRATION TESTS: resolver + hash table + cache + file storage + concurrency");

    TF_RUN(test_it_resolve_flow);
    TF_RUN(test_it_persistence_roundtrip);
    TF_RUN(test_it_bulk_resize_collision_health);
    TF_RUN(test_it_cname_chain);
    TF_RUN(test_it_concurrent_benchmark);

    TF_RUN(test_it_collision_diagnostics);
    TF_RUN(test_it_seed_and_batch_demo);
    TF_RUN(test_it_resolve_verbose_paths);
    TF_RUN(test_it_run_benchmark);

    return TF_END();
}
