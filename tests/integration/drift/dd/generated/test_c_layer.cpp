// The C layer of the shop domain (DS-1363), used by a program in C (shop_scenarios.c) and held to dd check: over the same
// instances it finds the same, byte for byte, and so does the metadomain's over the shop and the broken domain written as
// its instances. The library gives its callers the functions of its header and no other symbol.
#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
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
  ASSERT_EQ(shop_find(s, SHOP_KIND_customer, "bo", 2, &bo), SHOP_OK);
  ASSERT_EQ(shop_set_text(s, bo, SHOP_FIELD_since, "2026-02-01", 10), SHOP_OK);
  std::size_t left = 0;
  ASSERT_EQ(shop_check(s, &left), SHOP_OK);
  EXPECT_EQ(left, count - 1);
  shop_close(s);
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
