/* ============================================================================
 *  MODULE 10: DEPLOYMENT & PROJECT CLOSURE MODULE
 *  File: resolver.c
 * ==========================================================================*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../include/resolver.h"
#include "../include/logger.h"

/* Simulated upstream infrastructure - mirrors real-world DNS: root
 * servers, TLD servers, and public resolvers like BIND / Google DNS /
 * Cloudflare DNS.                                                         */
typedef struct UpstreamServer {
    const char *name;
    const char *ip;
    int simulated_latency_ms;
} UpstreamServer;

static UpstreamServer g_upstream_servers[] = {
    { "Root Server (a.root-servers.net)",      "198.41.0.4",   40 },
    { "TLD Server (.com/.net)",                  "192.5.6.30",   25 },
    { "BIND Authoritative Server",               "10.0.0.53",    12 },
    { "Google Public DNS",                       "8.8.8.8",      15 },
    { "Cloudflare DNS",                          "1.1.1.1",      10 }
};
#define NUM_UPSTREAM_SERVERS (int)(sizeof(g_upstream_servers)/sizeof(UpstreamServer))

static void simulate_recursive_walk(void) {
    printf("\n   Performing recursive resolution walk (cache miss)...\n");
    for (int i = 0; i < NUM_UPSTREAM_SERVERS; i++) {
        printf("     -> Querying %-38s (%s) ... %dms\n",
               g_upstream_servers[i].name,
               g_upstream_servers[i].ip,
               g_upstream_servers[i].simulated_latency_ms);
    }
}

void resolve_domain(HashTable **ht, DNSCache *cache, const char *domain_in, int verbose) {
    HashTable *table = *ht;
    char domain[MAX_DOMAIN_LEN];
    strncpy(domain, domain_in, MAX_DOMAIN_LEN - 1);
    domain[MAX_DOMAIN_LEN - 1] = '\0';
    to_lowercase(domain);

    struct timespec t_start, t_end;
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    DNSRecord *cached = cache_get(cache, domain);
    if (cached) {
        clock_gettime(CLOCK_MONOTONIC, &t_end);
        printf("\n[CACHE HIT] %s\n", domain);
        printf("   Type: %-6s  Resolved IP: %-16s  TTL: %us\n",
               record_type_name(cached->type), record_next_ip(cached), cached->ttl);
        if (verbose)
            printf("   Lookup time: %.4f ms (served from resolver cache)\n",
                   elapsed_ms_between(t_start, t_end));
        log_message(LOG_INFO, "Resolved '%s' via CACHE HIT", domain);
        return;
    }

    int probes = 0;
    DNSRecord *record = ht_lookup(table, domain, &probes);
    if (!record) {
        if (verbose) simulate_recursive_walk();
        clock_gettime(CLOCK_MONOTONIC, &t_end);
        printf("\n[NXDOMAIN] '%s' could not be resolved (not found in any zone).\n", domain);
        if (verbose)
            printf("   Total resolution time: %.4f ms\n", elapsed_ms_between(t_start, t_end));
        log_message(LOG_WARN, "NXDOMAIN for '%s'", domain);
        return;
    }

    /* Follow a single-level CNAME chain if present (simplified) */
    DNSRecord resolved = *record;
    if (resolved.type == REC_CNAME && resolved.ip_count > 0) {
        DNSRecord *target = ht_lookup(table, resolved.ips[0], NULL);
        if (target) {
            printf("\n[CNAME] %s -> %s\n", domain, resolved.ips[0]);
            resolved = *target;
        }
    }

    cache_put(cache, domain, resolved, resolved.ttl > 0 ? resolved.ttl : DEFAULT_TTL_SECONDS);

    clock_gettime(CLOCK_MONOTONIC, &t_end);
    printf("\n[CACHE MISS -> RESOLVED] %s\n", domain);
    printf("   Type: %-6s  Resolved IP: %-16s  TTL: %us  (hash probes: %d)\n",
           record_type_name(resolved.type), record_next_ip(&resolved), resolved.ttl, probes);
    if (verbose)
        printf("   Total resolution time: %.4f ms (authoritative table + cache insert)\n",
               elapsed_ms_between(t_start, t_end));
    log_message(LOG_INFO, "Resolved '%s' via authoritative table (probes=%d)", domain, probes);
}

void seed_records(HashTable **ht) {
    ht_insert(ht, "google.com",      make_record(REC_A, 300, "142.250.64.78", "142.250.64.110", NULL, NULL), 1);
    ht_insert(ht, "www.google.com",  make_record(REC_CNAME, 300, "google.com", NULL, NULL, NULL), 1);
    ht_insert(ht, "cloudflare.com",  make_record(REC_A, 300, "104.16.132.229", "104.16.133.229", NULL, NULL), 1);
    ht_insert(ht, "github.com",      make_record(REC_A, 600, "140.82.112.3", NULL, NULL, NULL), 1);
    ht_insert(ht, "anthropic.com",   make_record(REC_A, 600, "104.18.10.234", "104.18.11.234", NULL, NULL), 1);
    ht_insert(ht, "wikipedia.org",   make_record(REC_A, 900, "208.80.154.224", NULL, NULL, NULL), 1);
    ht_insert(ht, "amazon.com",      make_record(REC_A, 300, "205.251.242.103", "52.94.225.248", NULL, NULL), 1);
    ht_insert(ht, "netflix.com",     make_record(REC_A, 120, "52.6.68.24", "34.210.255.1", NULL, NULL), 1);
    ht_insert(ht, "mail.google.com", make_record(REC_MX, 300, "64.233.184.27", NULL, NULL, NULL), 1);
    ht_insert(ht, "ns1.google.com",  make_record(REC_NS, 3600, "216.239.32.10", NULL, NULL, NULL), 1);

    ht_insert(ht, "cdn.example.com", make_record(REC_A, 60,
              "23.1.10.10", "23.1.10.11", "23.1.10.12", "23.1.10.13"), 1);

    ht_insert(ht, "intranet.company.local",  make_record(REC_A, 3600, "10.0.1.10", NULL, NULL, NULL), 1);
    ht_insert(ht, "fileserver.company.local",make_record(REC_A, 3600, "10.0.1.20", NULL, NULL, NULL), 1);
    ht_insert(ht, "mail.company.local",      make_record(REC_MX, 3600, "10.0.1.30", NULL, NULL, NULL), 1);
    ht_insert(ht, "vpn.company.local",       make_record(REC_A, 1800, "10.0.1.40", NULL, NULL, NULL), 1);

    DNSRecord txt = make_record(REC_TXT, 3600, "v=spf1 include:_spf.google.com ~all", NULL, NULL, NULL);
    ht_insert(ht, "spf.example.com", txt, 1);

    printf("[SEED] %d real-world style records loaded into the authoritative "
           "zone table.\n", (*ht)->count);
    log_message(LOG_INFO, "Seeded demo records, table now has %d entries", (*ht)->count);
}

void bulk_generate_records(HashTable **ht, int count) {
    char domain[MAX_DOMAIN_LEN];
    for (int i = 0; i < count; i++) {
        snprintf(domain, sizeof(domain), "host%d.loadtest.net", i);
        char ip[MAX_IP_LEN];
        snprintf(ip, sizeof(ip), "10.%d.%d.%d", (i / 65536) % 256, (i / 256) % 256, i % 256);
        DNSRecord r = make_record(REC_A, DEFAULT_TTL_SECONDS, ip, NULL, NULL, NULL);
        ht_insert(ht, domain, r, 1);
    }
    printf("[BULK] Generated and inserted %d synthetic records "
           "(simulating large-scale network environment).\n", count);
    log_message(LOG_INFO, "Bulk-generated %d synthetic records", count);
}

void batch_resolve_demo(HashTable **ht, DNSCache *cache) {
    const char *demo_domains[] = {
        "google.com", "www.google.com", "github.com", "cloudflare.com",
        "anthropic.com", "cdn.example.com", "cdn.example.com",
        "cdn.example.com", "intranet.company.local", "no-such-domain.tld",
        "google.com" /* second time => should be a cache hit */
    };
    int n = (int)(sizeof(demo_domains) / sizeof(demo_domains[0]));
    printf("\n[DEMO] Resolving %d real-world-style domains in sequence...\n", n);
    for (int i = 0; i < n; i++) {
        resolve_domain(ht, cache, demo_domains[i], 0);
    }
    printf("\n[DEMO] Notice google.com's second lookup was a CACHE HIT, and\n");
    printf("       cdn.example.com rotated through different IPs - this is\n");
    printf("       exactly how CDN load balancing and resolver caching work\n");
    printf("       in real infrastructure (Cloudflare / Google DNS / BIND).\n");
}

void run_benchmark(HashTable *ht, int n) {
    if (ht->count == 0) {
        printf("Table is empty - load or seed some records before benchmarking.\n");
        return;
    }

    char **keys = (char **)malloc(sizeof(char *) * (size_t)ht->count);
    if (!keys) {
        fprintf(stderr, "FATAL: out of memory while allocating benchmark key array\n");
        log_message(LOG_ERROR, "run_benchmark: malloc failed for %d keys", ht->count);
        exit(1);
    }
    int k = 0;
    for (int i = 0; i < ht->capacity; i++) {
        HashNode *node = ht->buckets[i];
        while (node) {
            keys[k++] = node->key;
            node = node->next;
        }
    }

    struct timespec t_start, t_end;
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    volatile long dummy = 0;
    for (int i = 0; i < n; i++) {
        int idx = rand() % k;
        DNSRecord *r = ht_lookup(ht, keys[idx], NULL);
        if (r) dummy += r->ip_count;
    }

    clock_gettime(CLOCK_MONOTONIC, &t_end);
    double total_ms = elapsed_ms_between(t_start, t_end);

    printf("\n----------------------- BENCHMARK RESULTS -----------------------\n");
    printf("  Records in table         : %d\n", ht->count);
    printf("  Buckets (capacity)       : %d\n", ht->capacity);
    printf("  Total lookups performed  : %d\n", n);
    printf("  Total time               : %.3f ms\n", total_ms);
    printf("  Average time / lookup    : %.6f ms\n", total_ms / n);
    printf("  Lookups per second       : %.0f\n", (n / (total_ms / 1000.0)));
    printf("  (checksum %ld, ignore)\n", dummy);
    printf("-------------------------------------------------------------------\n");

    log_message(LOG_INFO, "Benchmark: %d lookups in %.3fms (%.0f lookups/sec)",
                n, total_ms, n / (total_ms / 1000.0));
    free(keys);
}
