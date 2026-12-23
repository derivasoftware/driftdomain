// The rules and definitions a document writes, evaluated by the store generated from the warehouse's domain as the engine
// evaluates them (DS-960, phase 4): over a document for each form of the language, right and wrong, the generated store's
// findings document is the engine's, byte for byte, and what both find of the rule language is what the case says.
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
#include "support/EngineCheck.hpp"
#include "support/Message.hpp"

namespace fs = std::filesystem;

class TestGeneratedRules : public ::testing::TestWithParam<std::string> {
 public:
  static std::vector<std::string> cases() {
    std::vector<std::string> out;
    const std::string suffix = ".instances.json";
    for (const auto& entry : fs::directory_iterator(fs::path(DD_WAREHOUSE) / "rules")) {
      const std::string name = entry.path().filename().string();
      if (name.size() > suffix.size() && name.ends_with(suffix)) out.push_back(name.substr(0, name.size() - suffix.size()));
    }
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

  /// Where a finding sits: file:line, "" for nowhere. Every code's: a broken rule's on what breaks it (DS-1016), the
  /// validator's on the clause line it reads, as the instance document writes its clauses' parts (DS-1019).
  static std::string place(const drift::dd::store::Ojson& f) {
    if (!f.contains("location")) return "";
    return f["location"]["file"].get<std::string>() + ":" + std::to_string(f["location"]["line"].get<int>());
  }

  /// What a findings document says of the rule language: (code, subject, message, place).
  static std::set<Said> rules(const std::string& document) {
    std::set<Said> out;
    const drift::dd::store::Ojson parsed = drift::dd::store::Ojson::parse(document);  // alive through the loop
    for (const auto& f : parsed["findings"]) {
      const std::string code = f["code"].get<std::string>();
      if (code.find("-RULE-") != std::string::npos) out.insert({code, f["subject"].get<std::string>(), Message::comparable(f["message"].get<std::string>()), place(f)});
    }
    return out;
  }
};

TEST_P(TestGeneratedRules, TheGeneratedStoreFindsWhatTheEngineFindsByteForByte) {
  const fs::path folder = fs::path(DD_WAREHOUSE) / "rules", instances = folder / (GetParam() + ".instances.json");
  std::ostringstream engine, err;
  support::EngineCheck::run({(fs::path(DD_WAREHOUSE) / "domain").string(), instances.string()}, engine, err);
  ASSERT_TRUE(err.str().empty()) << err.str();
  dd_generated::Store store;
  store.load(drift::dd::store::Ojson::parse(text(instances)));
  store.check();
  const std::string generated = store.document();
  EXPECT_EQ(generated, engine.str());
  std::set<Said> said;
  const drift::dd::store::Ojson expected = drift::dd::store::Ojson::parse(text(folder / (GetParam() + ".findings.json")));
  for (const auto& f : expected)
    said.insert({f["code"].get<std::string>(), f["subject"].get<std::string>(), Message::comparable(f["message"].get<std::string>()), place(f)});
  EXPECT_EQ(rules(generated), said);
}

TEST(TestGeneratedRulesOfTwoStores, EachReadsItsOwnRelationsWhicheverWasCheckedFirst) {
  const auto given = [](const std::string& name) {
    return drift::dd::store::Ojson::parse(TestGeneratedRules::text(fs::path(DD_WAREHOUSE) / "rules" / (name + ".instances.json")));
  };
  const auto engine = [](const std::string& name) {
    std::ostringstream out, err;
    support::EngineCheck::run({(fs::path(DD_WAREHOUSE) / "domain").string(), (fs::path(DD_WAREHOUSE) / "rules" / (name + ".instances.json")).string()},
                              out, err);
    return out.str();
  };
  dd_generated::Store first, second;  // both alive, so neither is where the other was
  first.load(given("valid"));
  first.check();
  second.load(given("relations"));
  second.check();
  EXPECT_EQ(first.document(), engine("valid"));
  EXPECT_EQ(second.document(), engine("relations"));
}

INSTANTIATE_TEST_SUITE_P(Cases, TestGeneratedRules, ::testing::ValuesIn(TestGeneratedRules::cases()),
                         [](const ::testing::TestParamInfo<std::string>& info) { return info.param; });
