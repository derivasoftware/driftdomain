// The C layer of the shop domain (DS-1363), used by a program in C (shop_scenarios.c) and held to dd check: over the same
// instances it finds the same, byte for byte, and so does the metadomain's over the shop and the broken domain written as
// its instances. The library gives its callers the functions of its header and no other symbol.
#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "support/EngineCheck.hpp"
#include "metadomain.h"
#include "shop.h"
#include "shop_scenarios.h"

class TestCLayer : public ::testing::Test {
 protected:
  static std::string text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
  static std::string ddCheck(const std::string& domain, const std::string& instances) {
    std::ostringstream out, err;
    support::EngineCheck::run({domain, instances}, out, err);
    EXPECT_EQ(err.str(), "");
    return out.str();
  }
  /// What the metadomain's C layer finds of instances written in .dd.
  static std::string metadomain(const std::string& path) {
    const std::string json = drift::dd::InstanceReader::document(path, "driftdomain").dump();
    metadomain_store* s = metadomain_open();
    EXPECT_EQ(metadomain_load(s, json.data(), json.size()), METADOMAIN_OK) << metadomain_error(s);
    std::size_t count = 0;
    EXPECT_EQ(metadomain_check(s, &count), METADOMAIN_OK) << metadomain_error(s);
    metadomain_text found{};
    EXPECT_EQ(metadomain_findings_json(s, &found), METADOMAIN_OK);
    const std::string out(found.data, found.size);
    metadomain_close(s);
    return out;
  }
  static void holds(const char* broken) { EXPECT_EQ(broken, nullptr) << broken; }
};

TEST_F(TestCLayer, ACProgramMakesChangesAndDeletesEntities) { holds(shop_makes_changes_and_deletes()); }
TEST_F(TestCLayer, ACProgramNavigatesRefsBothWays) { holds(shop_navigates_refs_both_ways()); }
TEST_F(TestCLayer, ACProgramReadsAndWritesEveryType) { holds(shop_reads_and_writes_every_type()); }
TEST_F(TestCLayer, ACProgramReadsAndWritesValuesWhole) { holds(shop_reads_and_writes_values_whole()); }
TEST_F(TestCLayer, ACProgramCopiesSavesAndRestoresAStore) { holds(shop_copies_saves_and_restores_a_store()); }
TEST_F(TestCLayer, ARefusalIsAStatusAndAMessageAndChangesNothing) { holds(shop_refuses_and_says_why()); }
TEST_F(TestCLayer, ADocumentIsLoadedWholeOrNotAtAll) { holds(shop_loads_a_document_whole_or_not_at_all()); }
TEST_F(TestCLayer, ChecksRunWhenAskedAndTheirFindingsStayUntilTheNext) { holds(shop_checks_when_asked()); }

TEST_F(TestCLayer, TheShopsInstancesFindWhatDdCheckFinds) {
  const std::string json = text(DD_SHOP "/shop.instances.json");
  shop_store* s = shop_open();
  ASSERT_EQ(shop_load(s, json.data(), json.size()), SHOP_OK) << shop_error(s);
  std::size_t count = 0;
  ASSERT_EQ(shop_check(s, &count), SHOP_OK) << shop_error(s);
  shop_text found{};
  ASSERT_EQ(shop_findings_json(s, &found), SHOP_OK);
  const std::string expected = ddCheck(DD_SHOP "/shop.dd", DD_SHOP "/shop.instances.json");
  EXPECT_EQ(std::string(found.data, found.size), expected);
  for (const char* code : {"E-ATTR-TYPE", "E-ATTR-UNKNOWN", "E-NAME-PATTERN", "E-MULTIPLICITY", "N-REF-OPEN", "E-ORDER-NO-CUSTOMER",
                           "W-ORDER-PAID-EMPTY", "H-ITEM-UNSOLD"})
    EXPECT_NE(expected.find(code), std::string::npos) << code << " is not among what the instances break";
  EXPECT_GT(count, 0u);
  // the value that was not of its type mended, its finding goes
  shop_entity bo = 0;
  ASSERT_EQ(shop_find(s, SHOP_KIND_CUSTOMER, "bo", 2, &bo), SHOP_OK);
  ASSERT_EQ(shop_set_text(s, bo, SHOP_FIELD_SINCE, "2026-02-01", 10), SHOP_OK);
  std::size_t left = 0;
  ASSERT_EQ(shop_check(s, &left), SHOP_OK);
  EXPECT_EQ(left, count - 1);
  shop_close(s);
}

// Every function the generator writes that takes a store and may fail, as its header declares them: each is called once, on
// a store checked just before. One that writes changes what is found, and the document of findings says so with no check
// asked for; one that reads leaves the store as it was. A function with no call here fails (DS-1381).
TEST_F(TestCLayer, NoFunctionOfTheHeaderWritesUnseenByTheFindings) {
  using Call = std::function<shop_status(shop_store*)>;
  const std::string base = R"({"ir": "dd-ir/0", "instances": [
    {"kind": "shop:customer", "name": "ana", "attributes": {"email": "ana@shop"}},
    {"kind": "shop:customer", "name": "bo", "attributes": {"vip": "no bool"}},
    {"kind": "shop:item", "name": "IT-1", "attributes": {"price": 1.5, "tags": ["new"], "stock": {"here": 2}}},
    {"kind": "shop:item", "name": "IT-2"},
    {"kind": "shop:order", "name": "first", "attributes": {"total": 3}, "refs": {"placed-by": ["ana"], "items": ["IT-1", "IT-9"]}},
    {"kind": "shop:order", "name": "second"}]})";
  const std::string more = R"({"ir": "dd-ir/0", "instances": [{"kind": "shop:order", "name": "third"}]})";
  enum : shop_entity { kAna = 1, kBo, kItem, kUnpriced, kFirst, kSecond };
  const auto textual = [](const char* text) {
    shop_value v{};
    v.type = SHOP_VALUE_TEXT;
    v.size = std::strlen(text);
    v.as.text = text;
    return v;
  };
  const auto many = [](std::int32_t type, const shop_value* items, std::size_t size) {
    shop_value v{};
    v.type = type;
    v.size = size;
    v.as.items = items;
    return v;
  };
  shop_entity made = 0;
  std::size_t count = 0;
  std::int64_t whole = 0;
  std::int32_t number = 0;
  double real = 0;
  shop_text said{};
  shop_value value{};
  shop_finding finding{};

  const std::map<std::string, Call> writes{
      {"load", [&](auto* s) { return shop_load(s, more.data(), more.size()); }},
      {"load_value", [&](auto* s) {
         const shop_value third[] = {textual("kind"), textual("shop:order"), textual("name"), textual("third")};
         const shop_value instances[] = {many(SHOP_VALUE_MAP, third, 2)};
         const shop_value members[] = {textual("ir"), textual("dd-ir/0"), textual("instances"), many(SHOP_VALUE_LIST, instances, 1)};
         const shop_value document = many(SHOP_VALUE_MAP, members, 2);
         return shop_load_value(s, &document);
       }},
      {"create", [&](auto* s) { return shop_create(s, SHOP_KIND_ORDER, "third", 5, &made); }},
      {"create_with", [&](auto* s) {
         const shop_field field = SHOP_FIELD_STATUS;
         const shop_value paid = textual("paid");
         return shop_create_with(s, SHOP_KIND_ORDER, "third", 5, &field, &paid, 1, &made);
       }},
      {"delete", [&](auto* s) { return shop_delete(s, kAna); }},
      {"set", [&](auto* s) {
         const shop_value paid = textual("paid");
         return shop_set(s, kSecond, SHOP_FIELD_STATUS, &paid);
       }},
      {"set_text", [&](auto* s) { return shop_set_text(s, kSecond, SHOP_FIELD_STATUS, "paid", 4); }},
      {"set_int", [&](auto* s) { return shop_set_int(s, kUnpriced, SHOP_FIELD_PRICE, 2); }},
      {"set_float", [&](auto* s) { return shop_set_float(s, kUnpriced, SHOP_FIELD_PRICE, 2.5); }},
      {"set_bool", [&](auto* s) { return shop_set_bool(s, kBo, SHOP_FIELD_VIP, 1); }},
      {"set_json", [&](auto* s) { return shop_set_json(s, kSecond, SHOP_FIELD_STATUS, "\"paid\"", 6); }},
      {"unset", [&](auto* s) { return shop_unset(s, kItem, SHOP_FIELD_PRICE); }},
      {"add", [&](auto* s) { return shop_add(s, kSecond, SHOP_REF_PLACED_BY, kAna); }},
      {"add_name", [&](auto* s) { return shop_add_name(s, kSecond, SHOP_REF_PLACED_BY, "nobody", 6); }},
      {"remove", [&](auto* s) { return shop_remove(s, kFirst, SHOP_REF_PLACED_BY, kAna); }},
      {"remove_name", [&](auto* s) { return shop_remove_name(s, kFirst, SHOP_REF_ITEMS, "IT-9", 4); }},
      {"clear", [&](auto* s) { return shop_clear(s, kFirst, SHOP_REF_ITEMS); }}};
  const std::map<std::string, Call> reads{
      {"find", [&](auto* s) { return shop_find(s, SHOP_KIND_ORDER, "first", 5, &made); }},
      {"next", [&](auto* s) { return shop_next(s, 0, 0, &made); }},
      {"kind_of", [&](auto* s) { return shop_kind_of(s, kAna, &number); }},
      {"name_of", [&](auto* s) { return shop_name_of(s, kAna, &said); }},
      {"get", [&](auto* s) { return shop_get(s, kItem, SHOP_FIELD_STOCK, &value); }},
      {"get_text", [&](auto* s) { return shop_get_text(s, kAna, SHOP_FIELD_EMAIL, &said); }},
      {"get_int", [&](auto* s) { return shop_get_int(s, kFirst, SHOP_FIELD_TOTAL, &whole); }},
      {"get_float", [&](auto* s) { return shop_get_float(s, kItem, SHOP_FIELD_PRICE, &real); }},
      {"get_bool", [&](auto* s) { return shop_get_bool(s, kAna, SHOP_FIELD_VIP, &number); }},
      {"get_json", [&](auto* s) { return shop_get_json(s, kItem, SHOP_FIELD_STOCK, &said); }},
      {"size", [&](auto* s) { return shop_size(s, kItem, SHOP_FIELD_STOCK, &count); }},
      {"item_key", [&](auto* s) { return shop_item_key(s, kItem, SHOP_FIELD_STOCK, 0, &said); }},
      {"item_text", [&](auto* s) { return shop_item_text(s, kItem, SHOP_FIELD_TAGS, 0, &said); }},
      {"item_int", [&](auto* s) { return shop_item_int(s, kItem, SHOP_FIELD_STOCK, 0, &whole); }},
      // the shop has no collection of floats or of bools: read as one, an int is refused
      {"item_float", [&](auto* s) { return shop_item_float(s, kItem, SHOP_FIELD_STOCK, 0, &real) == SHOP_E_TYPE ? SHOP_OK : SHOP_E_INTERNAL; }},
      {"item_bool", [&](auto* s) { return shop_item_bool(s, kItem, SHOP_FIELD_STOCK, 0, &number) == SHOP_E_TYPE ? SHOP_OK : SHOP_E_INTERNAL; }},
      {"item_json", [&](auto* s) { return shop_item_json(s, kItem, SHOP_FIELD_STOCK, 0, &said); }},
      {"targets", [&](auto* s) { return shop_targets(s, kFirst, SHOP_REF_ITEMS, &made, 1, &count); }},
      {"sources", [&](auto* s) { return shop_sources(s, kAna, SHOP_INVERSE_ORDERS, &made, 1, &count); }},
      {"check", [&](auto* s) { return shop_check(s, &count); }},
      {"finding_at", [&](auto* s) { return shop_finding_at(s, 0, &finding); }},
      {"findings_json", [&](auto* s) { return shop_findings_json(s, &said); }},
      {"save", [&](auto* s) { return shop_save(s, &said); }}};

  const auto image = [](shop_store* s) {
    shop_text out{};
    EXPECT_EQ(shop_save(s, &out), SHOP_OK) << shop_error(s);
    return std::string(out.data, out.size);
  };
  const auto found = [](shop_store* s) {
    shop_text out{};
    EXPECT_EQ(shop_findings_json(s, &out), SHOP_OK) << shop_error(s);
    return std::string(out.data, out.size);
  };
  const auto called = [&](const std::string& name, const Call& call, bool written) {
    SCOPED_TRACE("shop_" + name);
    shop_store* s = shop_open();
    // a store is restored into one that holds nothing
    if (name != "restore") {
      ASSERT_EQ(shop_load(s, base.data(), base.size()), SHOP_OK) << shop_error(s);
    }
    ASSERT_EQ(shop_check(s, &count), SHOP_OK) << shop_error(s);
    const std::string before = found(s), held = image(s);
    ASSERT_EQ(call(s), SHOP_OK) << shop_error(s);
    const std::string after = image(s);
    EXPECT_EQ(after != held, written) << "what it does to the store is not what this test says of it";
    shop_store* fresh = shop_open();  // what is found where nothing was checked before
    ASSERT_EQ(shop_restore(fresh, after.data(), after.size()), SHOP_OK) << shop_error(fresh);
    ASSERT_EQ(shop_check(fresh, &count), SHOP_OK) << shop_error(fresh);
    const std::string now = found(fresh);
    EXPECT_EQ(now != before, written) << "a write is seen only by what it changes in the findings";
    EXPECT_EQ(found(s), now);
    shop_close(fresh);
    shop_close(s);
  };

  shop_store* saved = shop_open();
  ASSERT_EQ(shop_load(saved, base.data(), base.size()), SHOP_OK) << shop_error(saved);
  const std::string kept = image(saved);
  shop_close(saved);
  std::map<std::string, Call> writers = writes;
  writers.emplace("restore", [&](auto* s) { return shop_restore(s, kept.data(), kept.size()); });

  const std::string header = text(DD_SHOP_HEADER);
  const std::regex declared("SHOP_API shop_status shop_([a-z_]+)\\(");
  std::set<std::string> functions, here;
  for (std::sregex_iterator at(header.begin(), header.end(), declared), end; at != end; ++at) functions.insert((*at)[1]);
  for (const auto& [name, call] : writers) here.insert(name);
  for (const auto& [name, call] : reads) here.insert(name);
  EXPECT_EQ(functions, here) << "a function of the header this test does not call, or one it calls that is gone";
  for (const auto& [name, call] : writers) called(name, call, true);
  for (const auto& [name, call] : reads) called(name, call, false);
}

TEST_F(TestCLayer, TheMetadomainsInstancesFindWhatDdCheckFinds) {
  const std::string clean = ddCheck(DD_METADOMAIN, DD_META_INSTANCES "/shop.dd");
  EXPECT_EQ(metadomain(DD_META_INSTANCES "/shop.dd"), clean);
  const std::string broken = ddCheck(DD_METADOMAIN, DD_META_INSTANCES "/broken.dd");
  EXPECT_NE(broken, clean);
  EXPECT_EQ(metadomain(DD_META_INSTANCES "/broken.dd"), broken);
}

#ifdef DD_NM
TEST_F(TestCLayer, TheLibraryGivesNoSymbolButItsHeadersFunctions) {
  FILE* nm = popen(DD_NM " -D --defined-only --format=posix \"" DD_SHOP_LIBRARY "\"", "r");
  ASSERT_NE(nm, nullptr);
  std::array<char, 4096> line{};
  std::size_t functions = 0;
  while (std::fgets(line.data(), line.size(), nm)) {
    const std::string symbol(line.data());
    if (symbol.rfind("shop_", 0) == 0) ++functions;
    else ADD_FAILURE() << symbol;
  }
  EXPECT_EQ(pclose(nm), 0);
  EXPECT_GT(functions, 30u);
}
#endif
