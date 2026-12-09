#include <gtest/gtest.h>

#include <fstream>
#include <string>
#include <vector>

#include "drift/dd/store/StoreBase.hpp"

using drift::dd::store::Instance;
using drift::dd::store::Ojson;
using drift::dd::store::StoreBase;

class StoreOfTwo : public StoreBase {
 public:
  StoreOfTwo() {
    for (const char* name : {"b", "a"}) {
      Instance i;
      i.domain = "t";
      i.name = name;
      instances.push_back(i);
    }
    instances[1].file = "w.json";
    instances[1].line = 3;
    instances[1].located = true;
  }
};

TEST(TestStoreBase, ANameIsBareInItsOwnDomainAndAListOfThemIsSorted) {
  const StoreOfTwo s;
  EXPECT_EQ(s.shown(0, "t"), "b");
  EXPECT_EQ(s.shown(0, "u"), "t:b");
  EXPECT_EQ(s.shown(std::vector<int>{0, 1}, "t"), "a, b");
}

TEST(TestStoreBase, TheDocumentListsEachFindingOnceSortedAndLocatedWhereKnown) {
  StoreOfTwo s;
  s.report("W-X", "warning", 1, "located");
  s.report("W-X", "warning", 0, "loose");
  s.report("W-X", "warning", 0, "loose");
  EXPECT_EQ(s.document(),
            "{\n  \"findings\": [\n    {\n      \"code\": \"W-X\",\n      \"severity\": \"warning\",\n      \"subject\": \"t:b\",\n"
            "      \"message\": \"loose\"\n    },\n    {\n      \"code\": \"W-X\",\n      \"severity\": \"warning\",\n"
            "      \"subject\": \"t:a\",\n      \"message\": \"located\",\n      \"location\": {\n        \"file\": \"w.json\",\n"
            "        \"line\": 3\n      }\n    }\n  ]\n}\n");
}

TEST(TestStoreBase, AFindingAboutOneInstanceSitsWhereAnotherIsWrittenWhenItIs) {
  StoreOfTwo s;
  s.report_at("W-X", "warning", 0, 1, "placed");  // about b, where a is written
  s.report_at("W-X", "warning", 1, 0, "kept");    // about a; b is nowhere: where a is
  ASSERT_EQ(s.findings.size(), 2u);
  EXPECT_EQ(s.findings[0].subject, "t:b");
  EXPECT_TRUE(s.findings[0].located);
  EXPECT_EQ(s.findings[0].line, 3);
  EXPECT_EQ(s.findings[1].subject, "t:a");
  EXPECT_EQ(s.findings[1].line, 3);
}

TEST(TestStoreBase, AFindingAboutAnInstanceSitsWhereAPartOfItIsWritten) {
  StoreOfTwo s;
  s.report_placed("E-X", "error", 1, "rules.ds", 7, "placed");  // a clause line's part (DS-1019)
  ASSERT_EQ(s.findings.size(), 1u);
  EXPECT_EQ(s.findings[0].subject, "t:a");
  EXPECT_TRUE(s.findings[0].located);
  EXPECT_EQ(s.findings[0].file, "rules.ds");
  EXPECT_EQ(s.findings[0].line, 7);
}

TEST(TestStoreBase, ASeverityTheDomainsDeclareDecidesWhatFailsAndWhatIsKeptApart) {
  StoreOfTwo s;
  s.severities = {{"error", {false, false}}, {"blocker", {true, false}}, {"coverage", {false, true}}};  // (DS-963)
  s.report("E-X", "error", 0, "declared not to fail");
  s.report("C-X", "coverage", 1, "kept apart");
  EXPECT_FALSE(s.fails());
  EXPECT_TRUE(s.keptApart("coverage"));
  EXPECT_FALSE(s.keptApart("warning"));  // declared by none: not apart
  const std::string written = s.document();
  EXPECT_NE(written.find("\"coverage\": ["), std::string::npos);
  EXPECT_LT(written.find("E-X"), written.find("\"coverage\""));
  EXPECT_GT(written.find("C-X"), written.find("\"coverage\""));
  s.report("B-X", "blocker", 0, "fails");
  EXPECT_TRUE(s.fails());
  StoreOfTwo plain;
  plain.report("E-X", "error", 0, "no row declared");
  EXPECT_TRUE(plain.fails());  // an error fails by its name when no domain declares it
}

TEST(TestStoreBase, AKeyChangedWhenTheLastTwoVersionsDifferOnIt) {
  StoreOfTwo s;
  s.instances[0].history = {Ojson{{"x", 1}}, Ojson{{"x", 2}, {"y", 0}}};
  EXPECT_TRUE(s.changed(0, "x"));
  EXPECT_TRUE(s.changed(0, "y"));
  EXPECT_FALSE(s.changed(0, "z"));
  EXPECT_FALSE(s.changed(1, "x"));  // no history
}

TEST(TestStoreBase, SetsCompareAsSetsAndNumbersAsJson) {
  EXPECT_TRUE(StoreBase::contains({1, 2}, 2));
  EXPECT_TRUE(StoreBase::same({2, 1, 1}, {1, 2}));
  EXPECT_EQ(StoreBase::number(1.5), "1.5");
}

TEST(TestStoreBase, AWrittenNameNamesATargetByItsNameOrQualifiedNameOrNothing) {
  StoreOfTwo s;
  s.instances[0].written["uses"] = {"a", "t:b", "z"};
  EXPECT_EQ(s.wrote(0, "uses"), (std::vector<std::string>{"a", "t:b", "z"}));
  EXPECT_TRUE(s.wrote(0, "other").empty());
  EXPECT_EQ(s.named({0, 1}, "a"), 1);
  EXPECT_EQ(s.named({0, 1}, "t:b"), 0);
  EXPECT_EQ(s.named({0, 1}, "u:b"), -1);
  EXPECT_EQ(s.named({0}, "a"), -1);
  EXPECT_EQ(StoreBase::entity(1), 1);
  EXPECT_THROW(StoreBase::entity(-1), drift::dd::store::Skip);
}

TEST(TestStoreBase, AFolderIsTheLastDirectoryOfTheFileAndNoLocationReadsAsAbsent) {
  StoreOfTwo s;
  s.instances[1].file = "spec/constraints/safety/CST-1.yaml";
  EXPECT_EQ(s.folder(1), "safety");
  s.instances[1].file = "CST-1.yaml";
  EXPECT_EQ(s.folder(1), "");
  EXPECT_THROW(s.folder(0), drift::dd::store::Skip);
}

TEST(TestStoreBase, ACheckWithNoForReportsWithNoSubjectAndNoLocation) {
  StoreOfTwo s;
  s.report_free("W-X", "warning", "m");
  EXPECT_EQ(s.document(), "{\n  \"findings\": [\n    {\n      \"code\": \"W-X\",\n      \"severity\": \"warning\",\n      \"subject\": \"\",\n      \"message\": \"m\"\n    }\n  ]\n}\n");
}

TEST(TestStoreBase, ADomainsOwnCodeAndSeverityReplaceACoreFindingsAboutItsInstances) {
  StoreOfTwo s;
  s.renames[{"t", "E-ATTR-TYPE"}] = {"W-FIELD-VALUE", "warning"};
  s.report("E-ATTR-TYPE", "error", 0, "m");
  s.instances[1].domain = "u";
  s.report("E-ATTR-TYPE", "error", 1, "m");
  ASSERT_EQ(s.findings.size(), 2u);
  EXPECT_EQ(s.findings[0].code, "W-FIELD-VALUE");
  EXPECT_EQ(s.findings[0].severity, "warning");
  EXPECT_EQ(s.findings[1].code, "E-ATTR-TYPE");  // another domain's instance keeps the core code
}

/// A written name's domain prefix is driftcore's QualifiedNames::split rule, read from the table the engine's and the
/// generator's tests read too (DS-1004).
/// Of the instances a name names, a lookup takes the first its ref accepts, else the first (DS-957).
TEST(TestStoreBase, ALookupTakesTheInstanceItsRefAcceptsAmongThoseThatShareAName) {
  StoreOfTwo s;
  s.byName["t:shared"] = {0, 1};
  EXPECT_EQ(s.lookup("t:shared", [](int id) { return id == 1; }), 1);
  EXPECT_EQ(s.lookup("t:shared", [](int) { return false; }), 0);
  EXPECT_EQ(s.lookup("t:none", [](int) { return true; }), -1);
}

TEST(TestStoreBase, ANamesDomainPrefixIsTheOneTheSharedTableGives) {
  std::ifstream in(std::string(DD_ENGINE_FIXTURES) + "/roots.json");
  const Ojson table = Ojson::parse(in);
  for (const auto& [name, root] : table.at("roots").items()) EXPECT_EQ(StoreBase::root(name), root.get<std::string>()) << name;
}
