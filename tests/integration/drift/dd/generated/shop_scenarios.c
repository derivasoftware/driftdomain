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
  OK(set_json(s, item, SHOP_FIELD_MARKS, "[\"urgent\", \"cold\", \"hand-made\", \"cold\"]")); /* an enum's, by their texts */
  OK(shop_get_json(s, item, SHOP_FIELD_MARKS, &text));
  HOLDS(is(text, "[\"cold\",\"hand-made\",\"urgent\"]"));
  REFUSED(SHOP_E_TYPE, set_json(s, item, SHOP_FIELD_MARKS, "[\"cold\", \"lost\"]"));
  HOLDS(strcmp(shop_error(s), "IT-1.marks is not a set<mark>: \"lost\" is none of urgent, hand-made, cold") == 0);
  OK(shop_item_text(s, item, SHOP_FIELD_MARKS, 1, &text));
  HOLDS(is(text, "hand-made"));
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

  /* the document is of what the store holds now, whoever checked and when */
  OK(shop_create(s, SHOP_KIND_CUSTOMER, "ana", 3, &ana));
  OK(shop_findings_json(s, &text));
  HOLDS(is(text, "{\n  \"findings\": []\n}\n"));
  shop_close(s);
  HOLDS((s = shop_open()) != NULL);
  HOLDS(make(s, SHOP_KIND_ORDER, "first") != 0);
  REFUSED(SHOP_E_ARGUMENT, shop_finding_at(s, 0, &finding));
  OK(shop_findings_json(s, &text));
  HOLDS(strstr(text.data, "E-ORDER-NO-CUSTOMER") != NULL);
  shop_close(s);
  return NULL;
}

static shop_value text_value(const char* text) {
  shop_value v = {SHOP_VALUE_TEXT, 0, {0}};
  v.size = strlen(text);
  v.as.text = text;
  return v;
}

static shop_value int_value(int64_t whole) {
  shop_value v = {SHOP_VALUE_INT, 0, {0}};
  v.as.whole = whole;
  return v;
}

/* a list of `size` items, or a map of `size` keys, each with its value after it */
static shop_value many_values(int32_t type, const shop_value* items, size_t size) {
  shop_value v = {SHOP_VALUE_NONE, 0, {0}};
  v.type = type;
  v.size = size;
  v.as.items = items;
  return v;
}

static int is_text(const shop_value* v, const char* expected) {
  return v->type == SHOP_VALUE_TEXT && v->size == strlen(expected) && memcmp(v->as.text, expected, v->size) == 0;
}

const char* shop_reads_and_writes_values_whole(void) {
  shop_store* s = shop_open();
  shop_entity ana, item, order, made = 99;
  shop_value v = {SHOP_VALUE_NONE, 0, {0}}, w = v, two[2], pairs[4], record[2], instance[4], document[4];
  shop_field fields[3];
  shop_text text;
  const uint64_t* writes = shop_writes(s);
  uint64_t before;
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  HOLDS((item = make(s, SHOP_KIND_ITEM, "IT-1")) != 0);
  HOLDS((order = make(s, SHOP_KIND_ORDER, "first")) != 0);

  /* each type of field, one value whole */
  v.type = SHOP_VALUE_BOOL;
  v.as.truth = 5; /* any but 0 is true */
  OK(shop_set(s, ana, SHOP_FIELD_VIP, &v));
  OK(shop_get(s, ana, SHOP_FIELD_VIP, &w));
  HOLDS(w.type == SHOP_VALUE_BOOL && w.as.truth == 1);
  v = text_value("2026-12-22");
  OK(shop_set(s, ana, SHOP_FIELD_SINCE, &v));
  OK(shop_get(s, ana, SHOP_FIELD_SINCE, &w));
  HOLDS(is_text(&w, "2026-12-22"));
  OK(shop_get(s, order, SHOP_FIELD_STATUS, &w));
  HOLDS(is_text(&w, "open"));
  v = int_value(12);
  OK(shop_set(s, order, SHOP_FIELD_TOTAL, &v));
  OK(shop_get(s, order, SHOP_FIELD_TOTAL, &w));
  HOLDS(w.type == SHOP_VALUE_INT && w.as.whole == 12);
  OK(shop_set(s, item, SHOP_FIELD_PRICE, &v)); /* a float takes an int */
  OK(shop_get(s, item, SHOP_FIELD_PRICE, &w));
  HOLDS(w.type == SHOP_VALUE_FLOAT && w.as.real == 12.0);

  /* a list as written, a set and a map sorted, a record in a list */
  two[0] = text_value("sale");
  two[1] = text_value("new");
  v = many_values(SHOP_VALUE_LIST, two, 2);
  OK(shop_set(s, ana, SHOP_FIELD_ALIASES, &v));
  OK(shop_get(s, ana, SHOP_FIELD_ALIASES, &w));
  HOLDS(w.type == SHOP_VALUE_LIST && w.size == 2 && is_text(&w.as.items[0], "sale") && is_text(&w.as.items[1], "new"));
  OK(shop_set(s, item, SHOP_FIELD_TAGS, &v));
  OK(shop_get(s, item, SHOP_FIELD_TAGS, &w));
  HOLDS(w.type == SHOP_VALUE_LIST && w.size == 2 && is_text(&w.as.items[0], "new"));
  pairs[0] = text_value("madrid");
  pairs[1] = int_value(3);
  pairs[2] = text_value("avila");
  pairs[3] = int_value(1);
  v = many_values(SHOP_VALUE_MAP, pairs, 2);
  OK(shop_set(s, item, SHOP_FIELD_STOCK, &v));
  OK(shop_get(s, item, SHOP_FIELD_STOCK, &w));
  HOLDS(w.type == SHOP_VALUE_MAP && w.size == 2 && is_text(&w.as.items[2], "madrid") && w.as.items[3].as.whole == 3);
  record[0] = text_value("item");
  record[1] = text_value("IT-1");
  two[0] = many_values(SHOP_VALUE_MAP, record, 1);
  v = many_values(SHOP_VALUE_LIST, two, 1);
  OK(shop_set(s, order, SHOP_FIELD_LINES, &v));
  OK(shop_get(s, order, SHOP_FIELD_LINES, &w));
  HOLDS(w.size == 1 && w.as.items[0].type == SHOP_VALUE_MAP && is_text(&w.as.items[0].as.items[1], "IT-1"));

  /* reads leave the count of writes; no value is an answer; a value of another type is refused and what was there stays */
  before = *writes;
  REFUSED(SHOP_E_ABSENT, shop_get(s, ana, SHOP_FIELD_EMAIL, &w));
  REFUSED(SHOP_E_MEMBER, shop_get(s, ana, SHOP_FIELD_TOTAL, &w));
  OK(shop_name_of(s, ana, &text));
  HOLDS(*writes == before);
  v = text_value("yesterday");
  REFUSED(SHOP_E_TYPE, shop_set(s, ana, SHOP_FIELD_SINCE, &v));
  v = text_value("\xff");
  REFUSED(SHOP_E_ARGUMENT, shop_set(s, ana, SHOP_FIELD_EMAIL, &v));
  v.type = SHOP_VALUE_NONE;
  REFUSED(SHOP_E_TYPE, shop_set(s, order, SHOP_FIELD_STATUS, &v));
  v.type = SHOP_VALUE_FLOAT;
  v.as.real = NAN;
  REFUSED(SHOP_E_TYPE, shop_set(s, item, SHOP_FIELD_PRICE, &v));
  v.type = 99;
  REFUSED(SHOP_E_ARGUMENT, shop_set(s, item, SHOP_FIELD_PRICE, &v));
  v = many_values(SHOP_VALUE_LIST, NULL, 1);
  REFUSED(SHOP_E_ARGUMENT, shop_set(s, ana, SHOP_FIELD_ALIASES, &v));
  REFUSED(SHOP_E_ARGUMENT, shop_set(s, ana, SHOP_FIELD_ALIASES, NULL));
  OK(shop_get(s, ana, SHOP_FIELD_SINCE, &w));
  HOLDS(is_text(&w, "2026-12-22"));
  OK(shop_unset(s, order, SHOP_FIELD_TOTAL));
  HOLDS(*writes != before);

  /* an entity with its fields, whole or not at all */
  fields[0] = SHOP_FIELD_STATUS;
  two[0] = text_value("paid");
  fields[1] = SHOP_FIELD_TOTAL;
  two[1] = int_value(7);
  OK(shop_create_with(s, SHOP_KIND_ORDER, "second", 6, fields, two, 2, &made));
  OK(shop_get(s, made, SHOP_FIELD_STATUS, &w));
  HOLDS(is_text(&w, "paid"));
  two[1] = text_value("seven");
  REFUSED(SHOP_E_TYPE, shop_create_with(s, SHOP_KIND_ORDER, "third", 5, fields, two, 2, &made));
  HOLDS(made == 0);
  REFUSED(SHOP_E_ARGUMENT, shop_create_with(s, SHOP_KIND_ORDER, "third", 5, NULL, two, 2, &made));
  OK(shop_find(s, SHOP_KIND_ORDER, "third", 5, &made));
  HOLDS(made == 0);
  OK(shop_create_with(s, SHOP_KIND_ORDER, "third", 5, NULL, NULL, 0, &made));

  /* a document given as a value */
  instance[0] = text_value("kind");
  instance[1] = text_value("shop:item");
  instance[2] = text_value("name");
  instance[3] = text_value("IT-2");
  two[0] = many_values(SHOP_VALUE_MAP, instance, 2);
  document[0] = text_value("ir");
  document[1] = text_value("dd-ir/0");
  document[2] = text_value("instances");
  document[3] = many_values(SHOP_VALUE_LIST, two, 1);
  v = many_values(SHOP_VALUE_MAP, document, 2);
  OK(shop_load_value(s, &v));
  OK(shop_find(s, SHOP_KIND_ITEM, "IT-2", 4, &made));
  HOLDS(made != 0);
  REFUSED(SHOP_E_EXISTS, shop_load_value(s, &v));
  v.size = 1;
  REFUSED(SHOP_E_DOCUMENT, shop_load_value(s, &v));
  shop_close(s);
  return NULL;
}

const char* shop_copies_saves_and_restores_a_store(void) {
  shop_store *s = shop_open(), *others[2];
  shop_entity ana, gone, order, found = 0;
  shop_text text, image;
  size_t count = 0, others_count = 0;
  int i;
  HOLDS((ana = make(s, SHOP_KIND_CUSTOMER, "ana")) != 0);
  HOLDS((gone = make(s, SHOP_KIND_ITEM, "IT-1")) != 0);
  HOLDS((order = make(s, SHOP_KIND_ORDER, "first")) != 0);
  OK(set_text(s, ana, SHOP_FIELD_EMAIL, "ana@\xc3\xa1vila"));
  OK(shop_add(s, order, SHOP_REF_PLACED_BY, ana));
  OK(shop_add_name(s, order, SHOP_REF_ITEMS, "IT-9", 4)); /* names nothing yet */
  OK(shop_delete(s, gone));
  OK(shop_check(s, &count));

  others[0] = shop_copy(s);
  OK(shop_save(s, &image));
  others[1] = shop_open();
  HOLDS(others[0] != NULL && others[1] != NULL);
  HOLDS(shop_restore(others[1], image.data, image.size) == SHOP_OK);
  REFUSED(SHOP_E_EXISTS, shop_restore(s, image.data, image.size));
  for (i = 0; i < 2; ++i) {
    shop_store* o = others[i]; /* the same entities at the same numbers, and what a check finds */
    HOLDS(shop_name_of(o, gone, &text) == SHOP_E_GONE);
    HOLDS(shop_get_text(o, ana, SHOP_FIELD_EMAIL, &text) == SHOP_OK && is(text, "ana@\xc3\xa1vila"));
    HOLDS(shop_targets(o, order, SHOP_REF_PLACED_BY, &found, 1, &count) == SHOP_OK && count == 1 && found == ana);
    HOLDS(shop_check(s, &count) == SHOP_OK && shop_check(o, &others_count) == SHOP_OK && count == others_count && count > 0);
    /* and nothing shared: what one writes the other does not read, and it outlives it */
    HOLDS(set_text(o, ana, SHOP_FIELD_EMAIL, "other") == SHOP_OK);
    OK(shop_get_text(s, ana, SHOP_FIELD_EMAIL, &text));
    HOLDS(is(text, "ana@\xc3\xa1vila"));
    HOLDS((found = make(o, SHOP_KIND_ITEM, "IT-9")) != 0 && found != order);
    HOLDS(shop_targets(s, order, SHOP_REF_ITEMS, NULL, 0, &count) == SHOP_OK && count == 0);
  }
  shop_close(others[1]);
  others[1] = shop_open();
  HOLDS(shop_restore(others[1], "{}", 2) == SHOP_E_DOCUMENT && shop_error(others[1])[0] != '\0');
  HOLDS(shop_next(others[1], 0, 0, &found) == SHOP_OK && found == 0); /* nothing of it */
  HOLDS(shop_copy(NULL) == NULL && shop_writes(NULL) == NULL);
  shop_close(s);
  HOLDS((s = others[0]) != NULL); /* the copy stands without the first */
  OK(shop_get_text(s, ana, SHOP_FIELD_EMAIL, &text));
  HOLDS(is(text, "other"));
  shop_close(others[1]);
  shop_close(s);
  return NULL;
}
