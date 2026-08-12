/* ============================================================================
 *  MODULE 1: USER INTERFACE MODULE
 *  File: ui.h
 *
 *  Every function the person at the keyboard actually sees: the menu,
 *  interactive add/delete/resolve prompts, the record listing screen, and
 *  the small file/demo sub-menus. Delegates all real work to the other
 *  modules; this layer only handles presentation and input collection
 *  (with Module 8 validation applied).
 *
 *  MENU DESIGN NOTE: the interactive menu intentionally shows only 9 core
 *  options plus Exit - related actions (save/load, demo & stress-test
 *  data) are grouped into small sub-menus so the screen stays simple and
 *  readable. The multi-threaded concurrency benchmark (Module 11) is not
 *  listed on screen at all, by request, but is still fully built and
 *  reachable by typing its hidden option number (77) - see main.c - so
 *  the pthread-based module and its automated tests are completely
 *  unaffected.
 * ==========================================================================*/

#ifndef UI_H
#define UI_H

#include "hash_table.h"
#include "dns_cache.h"

void ui_print_banner(void);
void ui_print_menu(void);

void ui_add_record_interactive(HashTable **ht);
void ui_delete_record_interactive(HashTable *ht);
void ui_resolve_interactive(HashTable **ht, DNSCache *cache);
void ui_print_all_records(HashTable *ht);

/* Combined view: hash-table stats + bucket distribution + resolver cache. */
void ui_show_statistics(HashTable *ht, DNSCache *cache);

/* Sub-menu: save the zone table to disk, or load one back in. */
void ui_file_menu(HashTable **ht);

/* Sub-menu: seed/reset demo records, run the scripted demo walkthrough,
 * bulk-generate synthetic records, or purge expired cache entries. */
void ui_demo_menu(HashTable **ht, DNSCache *cache);

#endif /* UI_H */
