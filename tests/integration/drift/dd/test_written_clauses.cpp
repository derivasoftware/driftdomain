// A check's clauses as its .dd writes them (DS-1374): dd read --clauses over files, each check's word by word with its
// source text, and the document dd read always wrote without the option.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "support/Shell.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestWrittenClauses : public testing::Test {
 protected:
  static std::string read(const std::vector<std::string>& args) {
    std::vector<std::string> all{"read"};
    all.insert(all.end(), args.begin(), args.end());
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(Commands::run(all, out, err), 0) << err.str();
    return out.str();
  }

  /// Every rule the units of a document and their members declare.
  static std::vector<Json*> rules(Json& document) {
    std::vector<Json*> out;
    const auto each = [&out](Json& holder) {
      if (holder.contains("rules"))
        for (Json& rule : holder["rules"]) out.push_back(&rule);
    };
    for (Json& domain : document["domains"])
      for (const char* units : {"traits", "entities"})
        for (Json& unit : domain[units]) {
          for (const char* members : {"attributes", "refs"})
            if (unit.contains(members))
              for (Json& member : unit[members]) each(member);
          each(unit);
        }
    return out;
  }

  /// The clauses of the one check of a domain holding `check`, read from a file of its own.
  static Json clausesOf(const std::string& check) {
    const fs::path file = fs::temp_directory_path() / ("dd-clauses-" + std::to_string(Shell::process()) + ".dd");
    std::ofstream(file, std::ios::binary) << "domain d {\n  entity c {\n    attribute n: int\n    ref all -> c [0..*]\n  }\n" + check + "}\n";
    const Json document = Json::parse(read({"--clauses", file.generic_string()}));
    fs::remove(file);
    return document["domains"][0]["checks"][0]["clauses"];
  }
};

TEST_F(TestWrittenClauses, GivesEachClauseOfATraitsAndOfAMembersRule) {
  const std::string file = (fs::path(DD_ENGINE_FIXTURES).parent_path() / "scene" / "kennel.dd").generic_string();
  Json asked = Json::parse(read({"--clauses", file}));
  std::map<std::string, Json> clauses;
  for (Json* rule : rules(asked)) clauses[rule->at("name").get<std::string>()] = rule->at("clauses");
  const std::map<std::string, Json> want = {
      {"year-known", Json::parse(R"j([["rule", "year-known : warning"], ["holds", "year > 1900"],
        ["message", "\"{name} is of year {year}\""]])j")},
      {"no-cycle", Json::parse(R"j([["rule", "no-cycle(mother) : error"]])j")},
      {"born-already", Json::parse(R"j([["rule", "born-already : error"], ["when", "year > 2020"], ["then", "year < 2024"],
        ["message", "\"{name} is not born yet\""]])j")}};
  EXPECT_EQ(clauses, want);
  for (Json* rule : rules(asked)) rule->erase("clauses");
  for (Json& check : asked["domains"][0]["checks"]) check.erase("clauses");
  EXPECT_EQ(asked.dump(2, ' ', false) + "\n", read({file}));
}

TEST_F(TestWrittenClauses, GivesEachClauseOfACheckItsWordAndItsSourceText) {
  const Json got = clausesOf(
      "  check W-A : warning {\n    for c x, y in x.all where any(c z where z == y)\n    always x.n  ==  1\n"
      "    values { n: count(x.all) }\n    report at x\n    binds y\n    message \"{x}; \\\"{n}\\\" where\"\n    fix \"none\"\n  }\n");
  EXPECT_EQ(got, Json::parse(R"j([["check", "W-A : warning"], ["for", "c x, y in x.all"], ["where", "any(c z where z == y)"],
    ["always", "x.n  ==  1"], ["values", "{ n: count(x.all) }"], ["report at", "x"], ["binds", "y"],
    ["message", "\"{x}; \\\"{n}\\\" where\""], ["fix", "\"none\""]])j"));
}

TEST_F(TestWrittenClauses, KeepsTheLinesOfALongClauseAndLeavesOutACommentBetweenTwo) {
  const Json got = clausesOf(
      "  check W-A : warning {\n    for c x\n    never x.n == 1 or  // the first\n      x.n == 2\n    // a note\n    message \"m\"\n  }\n");
  EXPECT_EQ(got, Json::parse(R"j([["check", "W-A : warning"], ["for", "c x"], ["never", "x.n == 1 or  // the first\n  x.n == 2"],
    ["message", "\"m\""]])j"));
}

TEST_F(TestWrittenClauses, LeavesTheDocumentAsItWasWhenNotAsked) {
  const std::string domain = (fs::path(DD_FIXTURES) / "domain-driftspec" / "input").generic_string();
  Json asked = Json::parse(read({"--clauses", domain}));
  ASSERT_FALSE(asked["domains"][0]["checks"].empty());
  for (Json& check : asked["domains"][0]["checks"]) {
    EXPECT_EQ(check["clauses"][0][0], "check");
    check.erase("clauses");
  }
  for (Json* rule : rules(asked)) rule->erase("clauses");
  EXPECT_EQ(asked.dump(2, ' ', false) + "\n", read({domain}));
}
