/* What a C program does with the shop's C layer (DS-1363): each scenario returns NULL, or the first thing that was not
 * as it says. */
#ifndef DD_TEST_SHOP_SCENARIOS_H
#define DD_TEST_SHOP_SCENARIOS_H

#ifdef __cplusplus
extern "C" {
#endif

const char* shop_makes_changes_and_deletes(void);
const char* shop_navigates_refs_both_ways(void);
const char* shop_reads_and_writes_every_type(void);
const char* shop_reads_and_writes_values_whole(void);
const char* shop_copies_saves_and_restores_a_store(void);
const char* shop_refuses_and_says_why(void);
const char* shop_loads_a_document_whole_or_not_at_all(void);
const char* shop_checks_when_asked(void);

#ifdef __cplusplus
}
#endif

#endif
