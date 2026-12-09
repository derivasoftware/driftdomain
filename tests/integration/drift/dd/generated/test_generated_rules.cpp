// The rules and definitions a document writes, evaluated by the store generated from domains/driftspec as dd check
// evaluates them (DS-960, phase 4): over every instance document of the rules oracle, the generated store's findings
// document is dd check's, byte for byte, and what both find of the rule language is ds's.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "dd_store.hpp"
#include "drift/dd/Commands.hpp"

namespace fs = std::filesystem;

class TestGeneratedRules : public ::testing::TestWithParam<std::string> {
 public:
  static std::vector<std::string> cases() {
    std::vector<std::string> out;
    for (const auto& entry : fs::directory_iterator(fs::path(DD_RULES_FIXTURES) / "cases")) out.push_back(entry.path().filename().string());
    std::sort(out.begin(), out.end());
    return out;
  }

  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  using Said = std::tuple<std::string, std::string, std::string, std::string>;  // code, subject, message, file:line

  /// Where a finding sits: file:line, "" for nowhere or for another code than E-RULE-BROKEN (DS-1016).
  /// Only a broken rule's: ds places the validator's findings on the line of the clause they read, which an instance
  /// document does not carry (one place an instance).
  static std::string place(const drift::dd::store::Ojson& f) {
    if (!f.contains("location") || f["code"].get<std::string>() != "E-RULE-BROKEN") return "";
    return f["location"]["file"].get<std::string>() + ":" + std::to_string(f["location"]["line"].get<int>());
  }

  /// What a findings document says of the rule language: (code, subject, message, place).
  static std::set<Said> rules(const std::string& document) {
    std::set<Said> out;
    const drift::dd::store::Ojson parsed = drift::dd::store::Ojson::parse(document);  // alive through the loop
    for (const auto& f : parsed["findings"]) {
      const std::string code = f["code"].get<std::string>();
      if (code.find("-RULE-") != std::string::npos) out.insert({code, f["subject"].get<std::string>(), f["message"].get<std::string>(), place(f)});
    }
    return out;
  }
};

TEST_P(TestGeneratedRules, TheGeneratedStoreFindsWhatDdCheckFindsByteForByte) {
  const fs::path dir = fs::path(DD_RULES_FIXTURES) / "cases" / GetParam();
  std::ostringstream engine, err;
  drift::dd::Commands::run({"check", (fs::path(DD_DOMAINS) / "driftspec").string(), (dir / "instances.json").string()}, engine, err);
  ASSERT_TRUE(err.str().empty()) << err.str();
  dd_generated::Store store;
  store.load(drift::dd::store::Ojson::parse(text(dir / "instances.json")));
  store.check();
  const std::string generated = store.document();
  EXPECT_EQ(generated, engine.str());
  std::set<Said> ds;
  for (const auto& f : drift::dd::store::Ojson::parse(text(dir / "findings.json")))
    ds.insert({f["code"].get<std::string>(), "driftspec:" + f["subject"].get<std::string>(), f["message"].get<std::string>(), place(f)});
  EXPECT_EQ(rules(generated), ds);
}

INSTANTIATE_TEST_SUITE_P(Cases, TestGeneratedRules, ::testing::ValuesIn(TestGeneratedRules::cases()),
                         [](const ::testing::TestParamInfo<std::string>& info) { return info.param; });
