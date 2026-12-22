#include "shop_scenarios.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "shop.h"

static char why[512];

/* ends the scenario at the first claim that does not hold, the store closed and its last error told */
#define HOLDS(claim)                                                                                                     \
  do {                                                                                                                   \
    if (!(claim)) {                                                                                                      \
      snprintf(why, sizeof why, "line %d: %s (last error: %s)", __LINE__, #claim, shop_error(s));                        \
      shop_close(s);                                                                                                     \
      return why;                                                                                                        \
    }                                                                                                                    \
  } while (0)
#define OK(call) HOLDS((call) == SHOP_OK)
#define REFUSED(status, call) HOLDS((call) == (status) && shop_error(s)[0] != '\0')

static int is(shop_text text, const char* expected) {
  return text.size == strlen(expected) && strcmp(text.data, expected) == 0;
}

static shop_entity make(shop_store* s, shop_kind kind, const char* name) {
  shop_entity e = 0;
  return shop_create(s, kind, name, strlen(name), &e) == SHOP_OK ? e : 0;
}

static shop_status set_text(shop_store* s, shop_entity e, shop_field field, const char* value) {
  return shop_set_text(s, e, field, value, strlen(value));
}

static shop_status set_json(shop_store* s, shop_entity e, shop_field field, const char* json) {
  return shop_set_json(s, e, field, json, strlen(json));
}

const char* shop_makes_changes_and_deletes(void) {
  shop_store* s = shop_open();
  shop_entity ana, bo, order, found = 99, at = 0;
  shop_kind kind = 0;
  shop_text text;
  int64_t total = 0;
  HOLDS(s != NULL);
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  HOLDS((order = make(s, SHOP_KIND_ORDER, "first")) != 0);
  HOLDS((bo = make(s, SHOP_KIND_CUSTOMER, "bo")) != 0);

  OK(shop_kind_of(s, order, &kind));
  HOLDS(kind == SHOP_KIND_ORDER);
  OK(shop_name_of(s, order, &text));
  HOLDS(is(text, "first"));

  /* a new entity has its defaults, and no value where there is none */
  OK(shop_get_text(s, order, SHOP_FIELD_STATUS, &text));
  HOLDS(is(text, "open"));
  REFUSED(SHOP_E_ABSENT, shop_get_int(s, order, SHOP_FIELD_TOTAL, &total));
  OK(shop_set_int(s, order, SHOP_FIELD_TOTAL, 12));
  OK(set_text(s, order, SHOP_FIELD_STATUS, "paid"));
  OK(shop_get_int(s, order, SHOP_FIELD_TOTAL, &total));
  HOLDS(total == 12);
  OK(shop_unset(s, order, SHOP_FIELD_TOTAL));
  OK(shop_unset(s, order, SHOP_FIELD_STATUS));
  REFUSED(SHOP_E_ABSENT, shop_get_int(s, order, SHOP_FIELD_TOTAL, &total));
  OK(shop_get_text(s, order, SHOP_FIELD_STATUS, &text));
  HOLDS(is(text, "open"));

  /* found by its kind or by the one it derives from, bare or with its domain */
  OK(shop_find(s, SHOP_KIND_PARTY, "bo", 2, &found));
  HOLDS(found == bo);
  OK(shop_find(s, SHOP_KIND_CUSTOMER, "shop:ana", 8, &found));
  HOLDS(found == ana);
  OK(shop_find(s, SHOP_KIND_ORDER, "ana", 3, &found));
  HOLDS(found == 0);

  /* walked in the order made, also past one deleted on the way */
  OK(shop_next(s, SHOP_KIND_PARTY, 0, &at));
  HOLDS(at == ana);
  OK(shop_delete(s, ana));
  OK(shop_next(s, SHOP_KIND_PARTY, ana, &at));
  HOLDS(at == bo);
  OK(shop_next(s, SHOP_KIND_PARTY, bo, &at));
  HOLDS(at == 0);

  /* a deleted entity is gone for good: its name is free, its number is not */
  REFUSED(SHOP_E_GONE, shop_name_of(s, ana, &text));
  REFUSED(SHOP_E_GONE, shop_delete(s, ana));
  HOLDS((found = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0 && found != ana);
  REFUSED(SHOP_E_GONE, shop_name_of(s, ana, &text));
  shop_close(s);
  return NULL;
}

const char* shop_navigates_refs_both_ways(void) {
  shop_store* s = shop_open();
  shop_entity ana, one, two, first, second, out[4] = {0, 0, 0, 0};
  size_t count = 9;
  HOLDS((first = make(s, SHOP_KIND_ORDER, "first")) != 0);
  HOLDS((second = make(s, SHOP_KIND_ORDER, "second")) != 0);
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  HOLDS((one = make(s, SHOP_KIND_ITEM, "IT-1")) != 0);
  HOLDS((two = make(s, SHOP_KIND_ITEM, "IT-2")) != 0);

  /* targets in the order written, sources in the order made */
  OK(shop_add(s, first, SHOP_REF_ITEMS, two));
  OK(shop_add(s, first, SHOP_REF_ITEMS, one));
  OK(shop_add(s, first, SHOP_REF_ITEMS, two)); /* again: once */
  OK(shop_targets(s, first, SHOP_REF_ITEMS, out, 4, &count));
  HOLDS(count == 2 && out[0] == two && out[1] == one);
  OK(shop_add(s, second, SHOP_REF_PLACED_BY, ana));
  OK(shop_add(s, first, SHOP_REF_PLACED_BY, ana));
  OK(shop_sources(s, ana, SHOP_INVERSE_ORDERS, out, 4, &count));
  HOLDS(count == 2 && out[0] == first && out[1] == second);

  /* asked how many first, then given fewer places than there are */
  OK(shop_targets(s, first, SHOP_REF_ITEMS, NULL, 0, &count));
  HOLDS(count == 2);
  out[1] = 77;
  OK(shop_targets(s, first, SHOP_REF_ITEMS, out, 1, &count));
  HOLDS(count == 2 && out[0] == two && out[1] == 77);

  OK(shop_remove(s, first, SHOP_REF_ITEMS, two));
  OK(shop_sources(s, two, SHOP_INVERSE_ORDERED_IN, out, 4, &count));
  HOLDS(count == 0);
  OK(shop_clear(s, first, SHOP_REF_ITEMS));
  OK(shop_sources(s, one, SHOP_INVERSE_ORDERED_IN, out, 4, &count));
  HOLDS(count == 0);

  /* a name written before its entity is made names it from then on, and nothing once it is deleted */
  OK(shop_add_name(s, first, SHOP_REF_ITEMS, "IT-3", 4));
  OK(shop_targets(s, first, SHOP_REF_ITEMS, out, 4, &count));
  HOLDS(count == 0);
  HOLDS((two = make(s, SHOP_KIND_ITEM, "IT-3")) != 0);
  OK(shop_targets(s, first, SHOP_REF_ITEMS, out, 4, &count));
  HOLDS(count == 1 && out[0] == two);
  OK(shop_delete(s, two));
  OK(shop_targets(s, first, SHOP_REF_ITEMS, out, 4, &count));
  HOLDS(count == 0);
  OK(shop_remove_name(s, first, SHOP_REF_ITEMS, "IT-3", 4));
  HOLDS((two = make(s, SHOP_KIND_ITEM, "IT-3")) != 0);
  OK(shop_targets(s, first, SHOP_REF_ITEMS, out, 4, &count));
  HOLDS(count == 0);

  /* a ref to any kind; one of a kind the ref does not take */
  OK(shop_add(s, first, SHOP_REF_ABOUT, second));
  REFUSED(SHOP_E_TYPE, shop_add(s, first, SHOP_REF_PLACED_BY, one));
  REFUSED(SHOP_E_TYPE, shop_add_name(s, first, SHOP_REF_PLACED_BY, "IT-1", 4));
  shop_close(s);
  return NULL;
}

const char* shop_reads_and_writes_every_type(void) {
  shop_store* s = shop_open();
  shop_entity ana, item, order;
  shop_text text;
  double price = 0;
  int32_t vip = 7;
  int64_t held = 0;
  size_t size = 0;
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  HOLDS((item = make(s, SHOP_KIND_ITEM, "IT-1")) != 0);
  HOLDS((order = make(s, SHOP_KIND_ORDER, "first")) != 0);

  OK(shop_set_bool(s, ana, SHOP_FIELD_VIP, 5)); /* any but 0 is true */
  OK(shop_get_bool(s, ana, SHOP_FIELD_VIP, &vip));
  HOLDS(vip == 1);
  OK(set_text(s, ana, SHOP_FIELD_SINCE, "2026-12-22"));
  OK(shop_get_text(s, ana, SHOP_FIELD_SINCE, &text));
  HOLDS(is(text, "2026-12-22"));
  OK(set_text(s, ana, SHOP_FIELD_EMAIL, "ana@\xc3\xa1vila")); /* a field of the kind it derives from */
  OK(shop_get_json(s, ana, SHOP_FIELD_EMAIL, &text));
  HOLDS(is(text, "\"ana@\xc3\xa1vila\""));
  OK(shop_set_text(s, ana, SHOP_FIELD_EMAIL, "a\0b", 3));
  OK(shop_get_text(s, ana, SHOP_FIELD_EMAIL, &text));
  HOLDS(text.size == 3 && memcmp(text.data, "a\0b", 4) == 0);

  OK(shop_set_float(s, item, SHOP_FIELD_PRICE, 2.5));
  OK(shop_get_float(s, item, SHOP_FIELD_PRICE, &price));
  HOLDS(price == 2.5);
  OK(shop_set_int(s, item, SHOP_FIELD_PRICE, 3));
  OK(shop_get_float(s, item, SHOP_FIELD_PRICE, &price));
  HOLDS(price == 3.0);

  /* a list as written, a set and a map sorted */
  OK(set_json(s, ana, SHOP_FIELD_ALIASES, "[\"b\", \"a\"]"));
  OK(shop_size(s, ana, SHOP_FIELD_ALIASES, &size));
  HOLDS(size == 2);
  OK(shop_item_text(s, ana, SHOP_FIELD_ALIASES, 0, &text));
  HOLDS(is(text, "b"));
  OK(shop_item_key(s, ana, SHOP_FIELD_ALIASES, 0, &text));
  HOLDS(is(text, ""));
  OK(set_json(s, item, SHOP_FIELD_TAGS, "[\"sale\", \"new\", \"sale\"]"));
  OK(shop_get_json(s, item, SHOP_FIELD_TAGS, &text));
  HOLDS(is(text, "[\"new\",\"sale\"]"));
  OK(set_json(s, item, SHOP_FIELD_STOCK, "{\"madrid\": 3, \"avila\": 1}"));
  OK(shop_item_key(s, item, SHOP_FIELD_STOCK, 1, &text));
  HOLDS(is(text, "madrid"));
  OK(shop_item_int(s, item, SHOP_FIELD_STOCK, 1, &held));
  HOLDS(held == 3);
  OK(set_json(s, order, SHOP_FIELD_LINES, "[{\"item\": \"IT-1\"}]")); /* records */
  OK(shop_item_json(s, order, SHOP_FIELD_LINES, 0, &text));
  HOLDS(is(text, "{\"item\":\"IT-1\"}"));

  /* a value of another type is refused, and what was there stays */
  REFUSED(SHOP_E_TYPE, set_text(s, ana, SHOP_FIELD_SINCE, "yesterday"));
  REFUSED(SHOP_E_TYPE, set_text(s, order, SHOP_FIELD_STATUS, "lost"));
  REFUSED(SHOP_E_TYPE, shop_set_int(s, ana, SHOP_FIELD_VIP, 1));
  REFUSED(SHOP_E_TYPE, shop_set_float(s, item, SHOP_FIELD_PRICE, NAN));
  REFUSED(SHOP_E_TYPE, set_json(s, item, SHOP_FIELD_STOCK, "{\"madrid\": \"three\"}"));
  REFUSED(SHOP_E_TYPE, shop_get_int(s, item, SHOP_FIELD_PRICE, &held));
  REFUSED(SHOP_E_TYPE, shop_get_text(s, item, SHOP_FIELD_TAGS, &text));
  REFUSED(SHOP_E_TYPE, shop_size(s, item, SHOP_FIELD_PRICE, &size));
  REFUSED(SHOP_E_ARGUMENT, shop_item_text(s, item, SHOP_FIELD_TAGS, 2, &text));
  OK(shop_get_text(s, ana, SHOP_FIELD_SINCE, &text));
  HOLDS(is(text, "2026-12-22"));
  OK(shop_item_int(s, item, SHOP_FIELD_STOCK, 1, &held));
  HOLDS(held == 3);
  shop_close(s);
  return NULL;
}

const char* shop_refuses_and_says_why(void) {
  shop_store* s = shop_open();
  shop_entity ana, e = 0;
  shop_text text;
  size_t count = 0;
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  REFUSED(SHOP_E_EXISTS, shop_create(s, SHOP_KIND_CUSTOMER, "ana", 3, &e));
  HOLDS(strcmp(shop_error(s), "shop:customer ana is in the store") == 0);
  REFUSED(SHOP_E_ABSTRACT, shop_create(s, SHOP_KIND_PARTY, "p", 1, &e));
  REFUSED(SHOP_E_ARGUMENT, shop_create(s, 99, "p", 1, &e));
  REFUSED(SHOP_E_ARGUMENT, shop_create(s, SHOP_KIND_CUSTOMER, "", 0, &e));
  REFUSED(SHOP_E_ARGUMENT, shop_create(s, SHOP_KIND_CUSTOMER, "\xff", 1, &e));
  REFUSED(SHOP_E_ARGUMENT, shop_create(s, SHOP_KIND_CUSTOMER, NULL, 3, &e));
  REFUSED(SHOP_E_ARGUMENT, shop_create(s, SHOP_KIND_CUSTOMER, "bo", 2, NULL));
  OK(shop_next(s, 0, ana, &e));
  HOLDS(e == 0); /* none of them made anything */
  REFUSED(SHOP_E_GONE, shop_get_text(s, 0, SHOP_FIELD_EMAIL, &text));
  REFUSED(SHOP_E_GONE, shop_get_text(s, 99, SHOP_FIELD_EMAIL, &text));
  REFUSED(SHOP_E_MEMBER, shop_get_text(s, ana, SHOP_FIELD_TOTAL, &text));
  HOLDS(strcmp(shop_error(s), "shop:customer has no field total") == 0);
  REFUSED(SHOP_E_ARGUMENT, shop_get_text(s, ana, 99, &text));
  REFUSED(SHOP_E_MEMBER, shop_targets(s, ana, SHOP_REF_ITEMS, NULL, 0, &count));
  REFUSED(SHOP_E_MEMBER, shop_sources(s, ana, SHOP_INVERSE_ORDERED_IN, NULL, 0, &count));
  REFUSED(SHOP_E_ARGUMENT, shop_name_of(s, ana, NULL));
  REFUSED(SHOP_E_ARGUMENT, set_json(s, ana, SHOP_FIELD_ALIASES, "[\"a\""));
  HOLDS(shop_check(NULL, &count) == SHOP_E_ARGUMENT);
  shop_close(NULL);
  shop_close(s);
  return NULL;
}

const char* shop_loads_a_document_whole_or_not_at_all(void) {
  static const char* const refused[] = {
      "{", "{\"instances\": []}", "{\"ir\": \"dd-ir/0\"}", "{\"ir\": \"dd-ir/0\", \"instances\": [{\"name\": \"x\"}]}",
      "{\"ir\": \"dd-ir/0\", \"instances\": [{\"kind\": \"shop:item\", \"name\": \"IT-7\"}, {\"kind\": \"shop:item\", \"name\": \"IT-8\", "
      "\"refs\": []}]}"};
  static const char more[] =
      "{\"ir\": \"dd-ir/0\", \"instances\": [{\"kind\": \"shop:order\", \"name\": \"first\", \"refs\": {\"placed-by\": [\"ana\"]}}]}";
  static const char again[] =
      "{\"ir\": \"dd-ir/0\", \"instances\": [{\"kind\": \"shop:item\", \"name\": \"IT-7\"}, {\"kind\": \"shop:customer\", \"name\": \"ana\"}]}";
  static const char abstract[] =
      "{\"ir\": \"dd-ir/0\", \"instances\": [{\"kind\": \"shop:item\", \"name\": \"IT-7\"}, {\"kind\": \"shop:party\", \"name\": \"p\"}]}";
  shop_store* s = shop_open();
  shop_entity ana, order = 0, e = 0, out[1] = {0};
  size_t i, count = 0;
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  for (i = 0; i < sizeof refused / sizeof *refused; ++i) REFUSED(SHOP_E_DOCUMENT, shop_load(s, refused[i], strlen(refused[i])));
  REFUSED(SHOP_E_EXISTS, shop_load(s, again, strlen(again)));
  REFUSED(SHOP_E_ABSTRACT, shop_load(s, abstract, strlen(abstract)));
  OK(shop_next(s, 0, ana, &e));
  HOLDS(e == 0); /* nothing of any of them */

  /* beside what the store holds, and naming it */
  OK(shop_load(s, more, strlen(more)));
  OK(shop_find(s, SHOP_KIND_ORDER, "first", 5, &order));
  HOLDS(order != 0);
  OK(shop_targets(s, order, SHOP_REF_PLACED_BY, out, 1, &count));
  HOLDS(count == 1 && out[0] == ana);
  shop_close(s);
  return NULL;
}

const char* shop_checks_when_asked(void) {
  shop_store* s = shop_open();
  shop_entity order, ana, item;
  shop_finding finding;
  shop_text text;
  size_t count = 9;
  OK(shop_check(s, &count));
  HOLDS(count == 0);
  HOLDS((order = make(s, SHOP_KIND_ORDER, "first")) != 0);
  HOLDS((item = make(s, SHOP_KIND_ITEM, "IT-1")) != 0);

  OK(shop_set_float(s, item, SHOP_FIELD_PRICE, 1.0));

  /* an order may lack its customer until a check is asked for */
  OK(shop_check(s, &count));
  HOLDS(count == 3); /* E-MULTIPLICITY and E-ORDER-NO-CUSTOMER of the order, H-ITEM-UNSOLD of the item */
  OK(shop_finding_at(s, 1, &finding));
  HOLDS(is(finding.code, "E-ORDER-NO-CUSTOMER") && is(finding.severity, "error") && is(finding.message, "first is placed by no customer"));
  HOLDS(is(finding.subject, "shop:first") && finding.entity == order && finding.fails == 1 && finding.apart == 0 && finding.located == 0);
  OK(shop_finding_at(s, 2, &finding));
  HOLDS(is(finding.code, "H-ITEM-UNSOLD") && finding.entity == item && finding.fails == 0 && finding.apart == 1);
  REFUSED(SHOP_E_ARGUMENT, shop_finding_at(s, 3, &finding));

  /* the findings stay while the store is mended, and go at the next check */
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  OK(shop_add(s, order, SHOP_REF_PLACED_BY, ana));
  OK(shop_add(s, order, SHOP_REF_ITEMS, item));
  OK(shop_finding_at(s, 2, &finding));
  HOLDS(is(finding.code, "H-ITEM-UNSOLD"));
  OK(shop_check(s, &count));
  HOLDS(count == 0);
  OK(shop_findings_json(s, &text));
  HOLDS(is(text, "{\n  \"findings\": []\n}\n"));

  /* and what a deletion breaks is found */
  OK(shop_delete(s, ana));
  OK(shop_check(s, &count));
  HOLDS(count == 2); /* N-REF-OPEN, E-ORDER-NO-CUSTOMER */
  OK(shop_finding_at(s, 1, &finding));
  HOLDS(is(finding.code, "N-REF-OPEN") && finding.entity == order);
  shop_close(s);
  return NULL;
}
