#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "ParsedDd.hpp"
#include "drift/dd/CheckClauses.hpp"

using drift::dd::CheckClauses;
using drift::dd::Json;

namespace {

Json clausesOf(const std::string& check) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees({{"a.dd", "domain d {\n" + check + "}\n"}});
  return CheckClauses::of(trees[0], ParsedDd::first(ParsedDd::first(trees[0].root(), "domain"), "check"));
}

}  // namespace

/// Every clause a check can write, by its word, in the order written, its text the source's: a string with its quotes
/// and escapes, a condition inside another clause no clause of its own (DS-1374).
TEST(TestCheckClauses, GivesEachClauseItsWordAndItsTextAsWritten) {
  const Json got = clausesOf(
      "  check W-A : warning {\n    for c x, y in x.all where any(c z where z == y)\n    always x.n  ==  1\n"
      "    values { n: count(x.all), m: x.n }\n    report at x\n    place at closing(x)\n    binds y\n"
      "    message \"{x}; \\\"{n}\\\" where\"\n    fix \"none\"\n  }\n");
  const Json want = Json::parse(R"j([["check", "W-A : warning"], ["for", "c x, y in x.all"], ["where", "any(c z where z == y)"],
    ["always", "x.n  ==  1"], ["values", "{ n: count(x.all), m: x.n }"], ["report at", "x"], ["place at", "closing(x)"],
    ["binds", "y"], ["message", "\"{x}; \\\"{n}\\\" where\""], ["fix", "\"none\""]])j");
  EXPECT_EQ(got, want);
}

/// A clause of several lines keeps them, each under the other as written, without the check's own indentation; a comment
/// inside it stays, one between two clauses is of neither, and a carriage return is no part of a line.
TEST(TestCheckClauses, KeepsTheLinesOfALongClauseUnderEachOther) {
  const Json got = clausesOf(
      "  check W-A : warning {\r\n    never x.a and  // the first\r\n      x.b or\r\n        x.c\r\n    // a note\r\n"
      "    message \"m\"\r\n  }\r\n");
  EXPECT_EQ(got[1], Json::array({"never", "x.a and  // the first\n  x.b or\n    x.c"}));
  EXPECT_EQ(got[2], Json::array({"message", "\"m\""}));
  EXPECT_EQ(got.size(), 3U);
}

/// A check on one line is read as one over many.
TEST(TestCheckClauses, ReadsACheckWrittenOnOneLine) {
  EXPECT_EQ(clausesOf("  check W-A : warning { for c x never x.a message \"m\" }\n").dump(),
            R"j([["check","W-A : warning"],["for","c x"],["never","x.a"],["message","\"m\""]])j");
}

/// A rule's condition with no word before it is its holds, one over several lines keeps them, and a comment beside a
/// clause is of none (DS-1375).
TEST(TestCheckClauses, GivesARulesConditionTheWordHoldsAndLeavesItsCommentsOut) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
      {{"a.dd", "domain d {\n  trait c {\n    rule r : error {\n      // why\n      a == 1 and\n        b == 2\n      message \"m\"  // so\n    }\n  }\n}\n"}});
  EXPECT_EQ(CheckClauses::ofRule(trees[0], ParsedDd::first(trees[0].root(), "rule")),
            Json::parse(R"j([["rule", "r : error"], ["holds", "a == 1 and\n  b == 2"], ["message", "\"m\""]])j"));
}
