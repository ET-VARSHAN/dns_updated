/* ============================================================================
 *  MODULE 1: USER INTERFACE MODULE
 *  File: ui.c
 * ==========================================================================*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/ui.h"
#include "../include/validation.h"
#include "../include/resolver.h"
#include "../include/collision_handling.h"
#include "../include/file_storage.h"
#include "../include/logger.h"
#include "../include/dns_types.h"

void ui_print_banner(void) {
    char ts[32];
    current_timestamp(ts, sizeof(ts));
    printf("############################################################\n");
    printf("#   DNS RESOLUTION SYSTEM - HASH TABLE BASED FAST LOOKUP  #\n");
    printf("#   Simulated real-world DNS / cache infrastructure        #\n");
    printf("############################################################\n");
    printf("  Session started: %s\n", ts);
}

void ui_print_menu(void) {
    printf("\n============================================================\n");
    printf(" DNS RESOLUTION SYSTEM - MAIN MENU\n");
    printf("============================================================\n");
    printf("  1. Resolve a domain\n");
    printf("  2. Add / update a DNS record\n");
    printf("  3. Delete a DNS record\n");
    printf("  4. List all zone records\n");
    printf("  5. View system statistics (table, collisions, cache)\n");
    printf("  6. Save / load zone data file\n");
    printf("  0. Exit\n");
    printf("============================================================\n");
    printf("Select an option: ");
}

void ui_add_record_interactive(HashTable **ht) {
    char domain[MAX_DOMAIN_LEN];
    char type_str[MAX_RECORD_TYPE_LEN];
    char ip1[MAX_IP_LEN], ip2[MAX_IP_LEN];
    char ttl_str[16];

    printf("Enter domain name: ");
    safe_read_line(domain, sizeof(domain));
    if (!validate_domain_name(domain)) {
        printf("Invalid domain name (need something like 'example.com').\n");
        return;
    }

    printf("Enter record type (A/AAAA/CNAME/MX/NS/TXT): ");
    safe_read_line(type_str, sizeof(type_str));
    RecordType type = parse_record_type(type_str);
    if (type == REC_UNKNOWN) { printf("Unknown record type.\n"); return; }

    printf("Enter primary value (IP address / target / text): ");
    safe_read_line(ip1, sizeof(ip1));
    if (strlen(ip1) == 0) { printf("Primary value cannot be empty.\n"); return; }
    if (type == REC_A && !validate_ipv4(ip1)) {
        printf("Warning: '%s' does not look like a valid IPv4 address, "
               "storing it anyway.\n", ip1);
    }

    printf("Enter secondary IP (optional, for CDN-style multi-IP, or leave blank): ");
    safe_read_line(ip2, sizeof(ip2));

    printf("Enter TTL in seconds (default %d): ", DEFAULT_TTL_SECONDS);
    safe_read_line(ttl_str, sizeof(ttl_str));
    unsigned int ttl = DEFAULT_TTL_SECONDS;
    if (strlen(ttl_str) > 0 && !validate_ttl_string(ttl_str, &ttl)) {
        printf("Invalid TTL, using default of %d seconds.\n", DEFAULT_TTL_SECONDS);
        ttl = DEFAULT_TTL_SECONDS;
    }

    DNSRecord record = make_record(type, ttl, ip1,
                                    strlen(ip2) > 0 ? ip2 : NULL, NULL, NULL);
    ht_insert(ht, domain, record, 1);
    printf("Record for '%s' inserted/updated successfully.\n", domain);
}

void ui_delete_record_interactive(HashTable *ht) {
    char domain[MAX_DOMAIN_LEN];
    printf("Enter domain name to delete: ");
    safe_read_line(domain, sizeof(domain));
    if (ht_delete(ht, domain)) {
        printf("Record for '%s' deleted.\n", domain);
    } else {
        printf("Record for '%s' not found.\n", domain);
    }
}

void ui_resolve_interactive(HashTable **ht, DNSCache *cache) {
    char domain[MAX_DOMAIN_LEN];
    printf("Enter domain name to resolve: ");
    safe_read_line(domain, sizeof(domain));
    if (strlen(domain) == 0) { printf("Domain cannot be empty.\n"); return; }
    resolve_domain(ht, cache, domain, 1);
}

void ui_print_all_records(HashTable *ht) {
    printf("\n---------------------------- ALL ZONE RECORDS ----------------------------\n");
    printf("  %-28s %-6s %-6s %s\n", "Domain", "Type", "TTL", "Value(s)");
    int shown = 0;
    for (int i = 0; i < ht->capacity; i++) {
        HashNode *node = ht->buckets[i];
        while (node) {
            printf("  %-28s %-6s %-6u ", node->key,
                   record_type_name(node->record.type), node->record.ttl);
            for (int j = 0; j < node->record.ip_count; j++) {
                printf("%s%s", node->record.ips[j],
                       (j < node->record.ip_count - 1) ? ", " : "");
            }
            printf("\n");
            shown++;
            node = node->next;
        }
    }
    if (shown == 0) printf("  (no records)\n");
    printf("  Total records: %d\n", shown);
    printf("----------------------------------------------------------------------------\n");
}

void ui_show_statistics(HashTable *ht, DNSCache *cache) {
    collision_print_stats(ht);
    collision_print_distribution(ht, 32);
    cache_print(cache);
}

void ui_file_menu(HashTable **ht) {
    char sub[8];
    printf("\n--- Save / Load Zone Data ---\n");
    printf("  1. Save current records to file\n");
    printf("  2. Load records from file\n");
    printf("  0. Back to main menu\n");
    printf("Select an option: ");
    safe_read_line(sub, sizeof(sub));
    int choice = atoi(sub);

    if (choice == 1) {
        char fname[128];
        printf("Filename to save to (default %s): ", ZONE_FILE_DEFAULT);
        safe_read_line(fname, sizeof(fname));
        const char *target = strlen(fname) > 0 ? fname : ZONE_FILE_DEFAULT;
        int n = file_storage_save(*ht, target);
        if (n >= 0) printf("Saved %d records to '%s'.\n", n, target);
        else printf("Failed to save zone file.\n");
    } else if (choice == 2) {
        char fname[128];
        printf("Filename to load from (default %s): ", ZONE_FILE_DEFAULT);
        safe_read_line(fname, sizeof(fname));
        const char *target = strlen(fname) > 0 ? fname : ZONE_FILE_DEFAULT;
        int n = file_storage_load(ht, target);
        if (n >= 0) printf("Loaded %d records from '%s'.\n", n, target);
        else printf("Failed to load zone file (does it exist?).\n");
    }
}

void ui_demo_menu(HashTable **ht, DNSCache *cache) {
    char sub[8];
    printf("\n--- Demo & Test Data Tools ---\n");
    printf("  1. Reseed real-world demo records\n");
    printf("  2. Batch-resolve demo domains (real-world mapping walkthrough)\n");
    printf("  3. Bulk-generate synthetic records (stress test)\n");
    printf("  4. Purge expired cache entries\n");
    printf("  0. Back to main menu\n");
    printf("Select an option: ");
    safe_read_line(sub, sizeof(sub));
    int choice = atoi(sub);

    switch (choice) {
        case 1:
            seed_records(ht);
            break;
        case 2:
            batch_resolve_demo(ht, cache);
            break;
        case 3: {
            char n_str[16];
            printf("How many synthetic records to generate? ");
            safe_read_line(n_str, sizeof(n_str));
            int n = atoi(n_str);
            if (n <= 0) n = 1000;
            bulk_generate_records(ht, n);
            break;
        }
        case 4:
            cache_purge_expired(cache);
            printf("Expired cache entries purged.\n");
            break;
        default:
            break;
    }
}
