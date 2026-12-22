// The rules and definitions a document writes, held to ds (DS-960): each case of tests/fixtures/rules/cases is a ds
// design (tests/fixtures/rules/designs) exported by ds and written as an instance document of the driftspec domain, with
// ds's findings of the rule language beside it (tools/rule_fixtures.py case). dd check of that document over
// domains/driftspec gives the same findings of the rule language, code, subject, message and place, word for word: dd's
// subject is the instance's, driftspec:<id>, ds's the id; the place is file:line, the instances placed where ds read them
// (DS-1016: a broken rule's finding sits on what breaks it).
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <nlohmann/json.hpp>

#include "drift/dd/Commands.hpp"

namespace fs = std::filesystem;
using Said = std::tuple<std::string, std::string, std::string, std::string>;  // code, subject, message, file:line

class TestRulesOracle : public ::testing::TestWithParam<std::string> {
 public:
  static std::vector<std::string> cases() {
    std::vector<std::string> out;
    for (const auto& entry : fs::directory_iterator(fs::path(DD_RULES_FIXTURES) / "cases")) out.push_back(entry.path().filename().string());
    std::sort(out.begin(), out.end());
    return out;
  }

  /// Where a finding sits: file:line, "" for nowhere. Every code's: a broken rule's on what breaks it (DS-1016), the
  /// validator's on the clause line it reads, as the instance document writes its clauses' parts (DS-1019).
  static std::string place(const nlohmann::json& f) {
    if (!f.contains("location")) return "";
    return f["location"]["file"].get<std::string>() + ":" + std::to_string(f["location"]["line"].get<int>());
  }

  static std::set<Said> ds(const fs::path& file) {
    std::ifstream in(file);
    std::set<Said> out;
    for (const auto& f : nlohmann::json::parse(in)) out.insert(Said(f["code"].get<std::string>(), "driftspec:" + f["subject"].get<std::string>(), message(f), place(f)));
    return out;
  }

  /// A finding's message, without why a pattern does not compile where the words are Microsoft's C++ library's own.
  static std::string message(const nlohmann::json& finding) {
    std::string out = finding["message"].get<std::string>();
#ifdef _MSC_VER
    static const std::string kWhy = "which does not compile: ";
    if (const auto at = out.find(kWhy); at != std::string::npos) out.resize(at + kWhy.size());
#endif
    return out;
  }

  static std::set<Said> dd(const std::string& written) {
    static const std::set<std::string> kCodes = {"E-RULE-UNKNOWN", "E-RULE-ARITY", "E-RULE-UNSAFE", "E-RULE-PATTERN",
                                                 "E-RULE-RESERVED", "W-RULE-NEVER-MATCHES", "E-RULE-BROKEN", "E-RULE-UNSTRATIFIED"};
    std::set<Said> out;
    const nlohmann::json document = nlohmann::json::parse(written);
    for (const auto& f : document["findings"])
      if (kCodes.count(f["code"].get<std::string>())) out.insert(Said(f["code"].get<std::string>(), f["subject"].get<std::string>(), message(f), place(f)));
    return out;
  }

  /// dd check over a case's instances: what it finds of the rule language, and what ds found.
  static std::pair<std::set<Said>, std::set<Said>> both(const std::string& name) {
    const fs::path dir = fs::path(DD_RULES_FIXTURES) / "cases" / name;
    std::ostringstream out, err;
    drift::dd::Commands::run({"check", (fs::path(DD_DOMAINS) / "driftspec").string(), (dir / "instances.json").string()}, out, err);
    EXPECT_TRUE(err.str().empty()) << err.str();
    return {dd(out.str()), ds(dir / "findings.json")};
  }
};

TEST_P(TestRulesOracle, ChecksTheRulesADocumentWritesAsDsChecksThem) {
  const auto [found, expected] = both(GetParam());
  EXPECT_EQ(found, expected);
}

/// The rules evaluated over the instances (phase 2): every E-RULE-BROKEN ds gives for the cases made to break rules.
TEST(TestRulesOracleEvaluation, TellsEachRuleTheInstancesBreakAsDsTellsIt) {
  for (const char* c : {"broken", "relations", "valid"}) {
    const auto [found, expected] = TestRulesOracle::both(c);
    EXPECT_EQ(found, expected) << c;
  }
}

/// The definitions computed (phase 3): recursion, negation in strata, a definition with none, through, arg().
TEST(TestRulesOracleDefinitions, ComputesTheDefinitionsARuleAppliesAsDsComputesThem) {
  for (const char* c : {"definitions", "applies", "args"}) {
    const auto [found, expected] = TestRulesOracle::both(c);
    EXPECT_EQ(found, expected) << c;
  }
}

INSTANTIATE_TEST_SUITE_P(Cases, TestRulesOracle, ::testing::ValuesIn(TestRulesOracle::cases()),
                         [](const ::testing::TestParamInfo<std::string>& info) { return info.param; });

/// Every case says something: the oracle holds each finding form of the rule language at least once.
TEST(TestRulesOracleCases, CoverEveryFindingOfTheRuleLanguage) {
  std::set<std::string> said;
  for (const std::string& c : TestRulesOracle::cases())
    for (const auto& f : TestRulesOracle::ds(fs::path(DD_RULES_FIXTURES) / "cases" / c / "findings.json")) said.insert(std::get<0>(f));
  EXPECT_EQ(said, (std::set<std::string>{"E-RULE-UNKNOWN", "E-RULE-ARITY", "E-RULE-UNSAFE", "E-RULE-PATTERN", "E-RULE-RESERVED",
                                         "W-RULE-NEVER-MATCHES", "E-RULE-BROKEN", "E-RULE-UNSTRATIFIED"}));
}

/// The driftspec domain read from its .dd files says which of its attributes are clauses of the rule language: a rule's
/// for, where, holds and never, a definition's parameters and if (DS-960, syntax(<clause>)).
TEST(TestRuleClauses, TheDriftspecDomainMarksTheClausesOfItsRulesAndDefinitions) {
  std::ostringstream ir, err;
  ASSERT_EQ(drift::dd::Commands::run({"read", (fs::path(DD_DOMAINS) / "driftspec").string()}, ir, err), 0) << err.str();
  std::map<std::string, std::map<std::string, std::string>> clauses;  // kind -> attribute -> clause
  const nlohmann::json document = nlohmann::json::parse(ir.str());
  for (const auto& e : document["domains"][0]["entities"])
    for (const auto& a : e["attributes"])
      if (a.contains("clause")) clauses[e["name"]][a["name"]] = a["clause"];
  EXPECT_EQ(clauses, (std::map<std::string, std::map<std::string, std::string>>{
                         {"logic.definition", {{"if", "if"}, {"parameters", "parameters"}}},
                         {"logic.rule", {{"for", "for"}, {"holds", "holds"}, {"never", "never"}, {"where", "where"}}}}));
}

/// A domain that names no clause of the rule language in syntax(<clause>) does not read: dd read says where and which
/// names it takes, and writes no document (DS-960).
TEST(TestRuleClauses, ADomainThatNamesNoClauseDoesNotRead) {
  const fs::path dir = fs::path(::testing::TempDir()) / "dd-no-clause";
  fs::create_directories(dir);
  std::ofstream(dir / "d.dd") << "domain d {\n  entity rule {\n    attribute holds: text? syntax(sentences)\n  }\n}\n";
  std::ostringstream ir, err;
  EXPECT_NE(drift::dd::Commands::run({"read", dir.string()}, ir, err), 0);
  EXPECT_TRUE(ir.str().empty());
  EXPECT_NE(err.str().find("d.dd:3:"), std::string::npos) << err.str();
  EXPECT_NE(err.str().find("syntax(sentences) names no clause of the rule language: for, where, holds, never, if or parameters"),
            std::string::npos)
      << err.str();
}
