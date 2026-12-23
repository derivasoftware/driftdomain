#include <gtest/gtest.h>

#include <cctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"
#include "support/Scratch.hpp"

namespace fs = std::filesystem;
using drift::dd::Json;
using drift::dd::Reader;

namespace {

const std::string kFixtures = DD_DESIGN_FIXTURES;

/// dd's own domain, as dd read gives it.
Json language() { return Reader::document(Reader::files({DD_METADOMAIN})); }

std::string bare(const std::string& name) { return name.substr(name.find_last_of(".:") + 1); }

/// What dd read --as says of every.dd when `language` describes it; "" when it writes it.
std::string refusal(const Json& language) {
  try {
    Reader::instancesOf({kFixtures + "/every.dd"}, language);
    return "";
  } catch (const drift::dd::ReadError& error) {
    return error.what();
  }
}

class TestDdReadAs : public testing::Test {
 protected:
  static void SetUpTestSuite() {
    const Json written = Reader::instancesOf({kFixtures + "/every.dd"}, language());
    for (const Json& one : written["instances"]) by_[one["name"].get<std::string>()] = one;
  }
  static const Json& of(const std::string& name) {
    static const Json kNone = Json::object({{"attributes", Json::object()}, {"refs", Json::object()}});
    const auto found = by_.find(name);
    EXPECT_NE(found, by_.end()) << "no instance " << name;
    return found == by_.end() ? kNone : found->second;
  }
  static inline std::map<std::string, Json> by_;
};

}  // namespace

TEST_F(TestDdReadAs, EachConstructIsAnInstanceOfTheKindNamedAsIt) {
  std::set<std::string> written;
  for (const auto& [name, one] : by_) written.insert(one["kind"].get<std::string>());
  const Json own = language();
  for (const Json& kind : own["domains"][0]["entities"])
    EXPECT_TRUE(written.count("driftdomain:" + kind["name"].get<std::string>())) << "every.dd writes no " << kind["name"];
}

TEST_F(TestDdReadAs, AFieldIsItsMemberAndANameWhatItStandsFor) {
  const Json& basket = of("every:basket");
  EXPECT_EQ(basket["attributes"], Json::object({{"name", "basket"}, {"concept", true}, {"top", true}, {"meaning", "what holds fruit"}}));
  EXPECT_EQ(basket["location"], Json::object({{"file", "every.dd"}, {"line", 20}}));
  EXPECT_EQ(of("every:inner.crate")["refs"]["base"], Json::array({"driftdomain:every:basket"}));  // found from its module outwards
  EXPECT_EQ(of("every:basket#ref.fruit")["refs"]["target"], Json::array({"driftdomain:every:fruit"}));
  EXPECT_EQ(of("every:basket#ref.any")["attributes"]["any-kind"], true);
  EXPECT_EQ(of("every:state")["attributes"]["values"], Json::array({"open", "paid"}));
  EXPECT_EQ(of("every#order")["refs"]["entities"], Json::array({"driftdomain:every:basket", "driftdomain:every:fruit"}));
  const Json& rule = of("every#rule.fruit-is-held")["attributes"];
  EXPECT_EQ(rule["title"], "Fruit is somewhere");
  EXPECT_EQ(rule["never"], "e base e");
  EXPECT_EQ(of("every#definition.near")["attributes"]["if"], "a fruit b\na fruit m, near(m, b)");  // a case a line
}

TEST_F(TestDdReadAs, ABaseOfTheCoreIsAnInstance) {
  EXPECT_EQ(of("every:thing")["refs"]["base"], Json::array({"driftdomain:static"}));
  EXPECT_EQ(of("static")["kind"], "driftdomain:kinds.entity");
}

TEST_F(TestDdReadAs, TheKindsAnExpressionRangesOverAreNamed) {
  EXPECT_EQ(of("every#predicate.heavy")["refs"]["ranges"], Json::array({"driftdomain:every:basket"}));
}

// the point of the form (DS-1204): what dd's own domain does not describe is refused at its line, never lost
TEST_F(TestDdReadAs, EachKindTakenFromTheLanguageIsMissedWhereItIsWritten) {
  const Json whole = language();
  const std::size_t count = whole["domains"][0]["entities"].size();
  ASSERT_GT(count, 30u);
  for (std::size_t k = 0; k < count; ++k) {
    Json less = whole;
    const std::string name = less["domains"][0]["entities"][k]["name"];
    less["domains"][0]["entities"].erase(k);
    const std::string said = refusal(less);
    EXPECT_NE(said.find("every.dd:"), std::string::npos) << "without the kind " << name << " it is written all the same: " << said;
    EXPECT_NE(said.find(bare(name)), std::string::npos) << name << ": " << said;
  }
}

TEST_F(TestDdReadAs, EachMemberTakenFromTheLanguageIsMissedWhereItIsWritten) {
  const Json whole = language();
  std::size_t taken = 0;
  for (std::size_t k = 0; k < whole["domains"][0]["entities"].size(); ++k)
    for (const char* group : {"attributes", "refs"})
      for (std::size_t m = 0; m < whole["domains"][0]["entities"][k][group].size(); ++m) {
        Json less = whole;
        Json& kind = less["domains"][0]["entities"][k];
        const std::string name = kind[group][m]["name"];
        if (name == "ranges") continue;  // no field: what it says is in the text of the expressions too
        kind[group].erase(m);
        ++taken;
        EXPECT_NE(refusal(less).find("every.dd:"), std::string::npos)
            << "without " << kind["name"] << "." << name << " every.dd is written all the same";
      }
  EXPECT_GT(taken, 90u);
}

// a word the grammar takes or leaves with no field would tell nothing to who reads the tree: no kind could miss it
TEST_F(TestDdReadAs, NoOptionalWordOfTheGrammarGoesWithoutAField) {
  std::ifstream in(DD_GRAMMAR, std::ios::binary);
  const Json grammar = Json::parse(in);
  std::vector<std::string> loose;
  const auto word = [](const Json& rule) {
    return rule["type"] == "STRING" && std::isalpha(static_cast<unsigned char>(rule["value"].get<std::string>().front()));
  };
  const std::function<void(const std::string&, const Json&)> walk = [&](const std::string& name, const Json& rule) {
    if (!rule.is_object() || rule.value("type", "") == "FIELD" || rule.value("type", "") == "TOKEN") return;
    if (rule.value("type", "") == "CHOICE" || rule.value("type", "") == "REPEAT")
      for (const Json& one : rule.contains("members") ? rule["members"] : Json::array({rule["content"]}))
        if (word(one)) loose.push_back(name + ": " + one["value"].get<std::string>());
    if (rule.contains("members"))
      for (const Json& one : rule["members"]) walk(name, one);
    if (rule.contains("content")) walk(name, rule["content"]);
  };
  for (const auto& [name, rule] : grammar["rules"].items()) walk(name, rule);
  EXPECT_EQ(loose, (std::vector<std::string>{"boolean: true", "boolean: false"}));  // the text of a boolean is its value
}

TEST_F(TestDdReadAs, ADomainInSeveralFilesIsOneAndALayerJoinsTwo) {
  const fs::path folder = support::Scratch::own() / "dd-design-instances-several";
  support::Scratch::writeAt(folder / "a.dd", "domain one { module m { entity a : static { } } }\n");
  support::Scratch::writeAt(folder / "b.dd", "domain one { module m { entity b : a { } } }\ndomain two { entity c : static { } }\n");
  support::Scratch::writeAt(folder / "c.dd", "layer both uses one, two { relation r { from one:m.a to two:c } }\n");
  std::ostringstream out, err;
  ASSERT_EQ(drift::dd::Commands::run({"read", "--as", DD_METADOMAIN, folder.string()}, out, err), 0) << err.str();
  fs::remove_all(folder);
  std::map<std::string, Json> by;
  const Json written = Json::parse(out.str());
  for (const Json& one : written["instances"]) EXPECT_TRUE(by.emplace(one["name"], one).second) << one["name"] << " twice";
  EXPECT_EQ(by.at("one")["refs"]["items"], Json::array({"driftdomain:one#module.m"}));
  EXPECT_EQ(by.at("one#module.m")["refs"]["items"], Json::array({"driftdomain:one:m.a", "driftdomain:one:m.b"}));
  EXPECT_EQ(by.at("one:m.b")["refs"]["base"], Json::array({"driftdomain:one:m.a"}));
  EXPECT_EQ(by.at("c.dd#layer.both#relation.r#relation-end.2")["refs"]["kind"], Json::array({"driftdomain:two:c"}));
}

TEST_F(TestDdReadAs, WhatDdReadRefusesIsRefusedTheSameAndTheOptionTakesTwo) {
  const auto run = [](const std::vector<std::string>& args) {
    std::ostringstream out, err;
    EXPECT_EQ(drift::dd::Commands::run(args, out, err), 1) << out.str();
    EXPECT_TRUE(out.str().empty());
    return err.str();
  };
  const fs::path file =
      support::Scratch::own().write("dd-design-instances-twice.dd", "domain one { entity a : static { } entity a : static { } }\n");
  EXPECT_EQ(run({"read", "--as", DD_METADOMAIN, file.string()}), run({"read", file.string()}));
  fs::remove(file);
  EXPECT_EQ(run({"read", "--as"}), "dd: read --as names no domain\n");
  EXPECT_EQ(run({"read", "--as", DD_METADOMAIN}), "dd: read --as takes the domains to write too\n");
}
