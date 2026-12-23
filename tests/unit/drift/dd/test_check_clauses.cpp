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
  return CheckClauses::of(trees[0], ParsedDd::first(ParsedDd::first(trees[0].root(), "domain"), "diagnostic"));
}

}  // namespace

/// Every clause a diagnostic can write, by its word, in the order written, its text the source's: a string with its quotes
/// and escapes, a word of a clause inside another's text no clause (DS-1374).
TEST(TestCheckClauses, GivesEachClauseItsWordAndItsTextAsWritten) {
  const Json got = clausesOf(
      "  diagnostic W-A : warning \"an a\" fix \"none\" {\n    for c x, y in x.all where x all z,  z is c\n    holds x.n  =  1\n"
      "    values { n: count(x.all), m: x.n }\n    report at x\n    place at closing(x)\n    binds y\n"
      "    message \"{x}; \\\"{n}\\\" where\"\n  }\n");
  const Json want = Json::parse(R"j([["diagnostic", "W-A : warning \"an a\""], ["fix", "\"none\""], ["for", "c x, y in x.all"],
    ["where", "x all z,  z is c"], ["holds", "x.n  =  1"], ["values", "{ n: count(x.all), m: x.n }"], ["report at", "x"], ["place at", "closing(x)"],
    ["binds", "y"], ["message", "\"{x}; \\\"{n}\\\" where\""]])j");
  EXPECT_EQ(got, want);
}

/// A clause of several lines keeps them, each under the other as written, without the diagnostic's own indentation; a comment
/// inside it stays, one between two clauses is of neither, and a carriage return is no part of a line.
TEST(TestCheckClauses, KeepsTheLinesOfALongClauseUnderEachOther) {
  const Json got = clausesOf(
      "  diagnostic W-A : warning {\r\n    never x.a = 1,  // the first\r\n      x.b = 2,\r\n        x.c = 3\r\n    // a note\r\n"
      "    message \"m\"\r\n  }\r\n");
  EXPECT_EQ(got[1], Json::array({"never", "x.a = 1,  // the first\n  x.b = 2,\n    x.c = 3"}));
  EXPECT_EQ(got[2], Json::array({"message", "\"m\""}));
  EXPECT_EQ(got.size(), 3U);
}

/// A diagnostic on one line is read as one over many.
TEST(TestCheckClauses, ReadsADiagnosticWrittenOnOneLine) {
  EXPECT_EQ(clausesOf("  diagnostic W-A : warning { for c x never x is a message \"m\" }\n").dump(),
            R"j([["diagnostic","W-A : warning"],["for","c x"],["never","x is a"],["message","\"m\""]])j");
}
