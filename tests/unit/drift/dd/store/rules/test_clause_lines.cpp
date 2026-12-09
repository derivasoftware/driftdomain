// Where a finding about a part of a formula sits (DS-1019): each range and literal numbered among its key's parts, the
// clause lines an instance document writes, and the place of a part among them.
#include <gtest/gtest.h>

#include "FakeFacts.hpp"
#include "drift/dd/store/rules/Binder.hpp"
#include "drift/dd/store/rules/ClauseLines.hpp"
#include "drift/dd/store/rules/Rules.hpp"

using namespace drift::dd::store::rules;
using drift::dd::store::Ojson;

TEST(TestClauseLines, ReadsTheLinesADocumentWritesAndNothingOfAnotherShape) {
  const auto lines = ClauseLines::of(Ojson::parse(R"([
    {"key": "for", "location": {"file": "a.ds", "line": 3}, "parts": [{"file": "a.ds", "line": 3}, {"file": "a.ds", "line": 3}]},
    {"key": "holds", "location": {"file": "a.ds", "line": 4}, "parts": [{"file": "a.ds", "line": 4, "column": 9}]}])"));
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_EQ(lines[0].key, "for");
  EXPECT_EQ(lines[0].parts.size(), 2u);
  EXPECT_EQ(lines[1].location.line, 4);
  EXPECT_EQ(lines[1].parts[0].file, "a.ds");
  EXPECT_TRUE(ClauseLines::of(Ojson()).empty());
  EXPECT_TRUE(ClauseLines::of(Ojson::parse(R"([{"line": 3}])")).empty());
}

TEST(TestClauseLines, PlacesThePartOfAKeyCountingEveryLineOfThatKeyInOrder) {
  const auto lines = ClauseLines::of(Ojson::parse(R"([
    {"key": "where", "location": {"file": "a.ds", "line": 4}, "parts": [{"file": "a.ds", "line": 4}]},
    {"key": "holds", "location": {"file": "a.ds", "line": 5}, "parts": [{"file": "a.ds", "line": 5}]},
    {"key": "where", "location": {"file": "a.ds", "line": 6}, "parts": [{"file": "a.ds", "line": 6}, {"file": "a.ds", "line": 7}]}])"));
  EXPECT_EQ(ClauseLines::place(lines, {"where", 0})->line, 4);
  EXPECT_EQ(ClauseLines::place(lines, {"where", 2})->line, 7);  // the second where line's second part
  EXPECT_EQ(ClauseLines::place(lines, {"holds", 0})->line, 5);
  EXPECT_EQ(ClauseLines::place(lines, {"where", 3}), nullptr);  // the lines do not hold it
  EXPECT_EQ(ClauseLines::place(lines, {"never", 0}), nullptr);
  EXPECT_EQ(ClauseLines::place(lines, {}), nullptr);  // no part: the formula's own place
}

TEST(TestBinder, NumbersEachRangeAndLiteralAmongItsKeysPartsAcrossItsLines) {
  const FakeFacts facts;
  std::vector<RuleFinding> out;
  const auto f = Binder(facts).bind("p@m::r", true,
                                    {{"for", "class c, module m"}, {"where", "c uses d; c is abstract"}, {"holds", "c uses d; d uses c, c = d"}},
                                    {}, out);
  ASSERT_TRUE(f);
  EXPECT_EQ(f->ranges[1].part.key, "for");
  EXPECT_EQ(f->ranges[1].part.index, 1);
  EXPECT_EQ(f->where[1].part.index, 1);  // the second where line's literal
  ASSERT_EQ(f->claims.size(), 2u);
  EXPECT_EQ(f->claims[1][1].part.key, "holds");
  EXPECT_EQ(f->claims[1][1].part.index, 2);  // the holds' third part: the second line's second literal
}

TEST(TestRules, PlacesAFindingAboutAPartWhereItsClauseLinesWriteIt) {
  const FakeFacts facts;
  Written t{"p@m::t", true, {{"for", "class c"}, {"holds", "c uses d; c likes d"}}, {}, {}};
  t.lines = ClauseLines::of(Ojson::parse(R"([
    {"key": "for", "location": {"file": "a.ds", "line": 2}, "parts": [{"file": "a.ds", "line": 2}]},
    {"key": "holds", "location": {"file": "a.ds", "line": 3}, "parts": [{"file": "a.ds", "line": 3}]},
    {"key": "holds", "location": {"file": "a.ds", "line": 4}, "parts": [{"file": "a.ds", "line": 4}]}])"));
  const Rules rules(facts, {t, {"p@m::name", false, {{"if", "a uses b"}}, {"a", "b"}, {}}});
  ASSERT_EQ(rules.findings().size(), 2u);
  EXPECT_EQ(rules.findings()[0].code, "E-RULE-RESERVED");  // about the definition itself: no part, no place
  EXPECT_TRUE(rules.findings()[0].place.file.empty());
  EXPECT_EQ(rules.findings()[1].code, "E-RULE-UNKNOWN");  // likes: the second holds line
  EXPECT_EQ(rules.findings()[1].place.file, "a.ds");
  EXPECT_EQ(rules.findings()[1].place.line, 4);
}

TEST(TestClauseLines, CountsThePartsEveryLineOfAKeyWrites) {
  const auto lines = ClauseLines::of(Ojson::parse(R"([
    {"key": "where", "location": {"file": "a.ds", "line": 4}, "parts": [{"file": "a.ds", "line": 4}]},
    {"key": "where", "location": {"file": "a.ds", "line": 6}, "parts": [{"file": "a.ds", "line": 6}, {"file": "a.ds", "line": 6}]}])"));
  EXPECT_EQ(ClauseLines::parts(lines, "where"), 3u);
  EXPECT_EQ(ClauseLines::parts(lines, "holds"), 0u);
}

TEST(TestRules, PlacesNothingOfAKeyWhosePartsDdReadsOtherwiseThanTheLinesWriteThem) {
  const FakeFacts facts;
  // the holds reads two literals; its lines write three parts: pairing them by position could place one on another's line
  Written t{"p@m::t", true, {{"for", "class c"}, {"holds", "c uses d; c likes d"}}, {}, {}};
  t.lines = ClauseLines::of(Ojson::parse(R"([
    {"key": "for", "location": {"file": "a.ds", "line": 2}, "parts": [{"file": "a.ds", "line": 2}]},
    {"key": "holds", "location": {"file": "a.ds", "line": 3}, "parts": [{"file": "a.ds", "line": 3}, {"file": "a.ds", "line": 3}]},
    {"key": "holds", "location": {"file": "a.ds", "line": 4}, "parts": [{"file": "a.ds", "line": 4}]}])"));
  const Rules rules(facts, {t});
  ASSERT_EQ(rules.findings().size(), 1u);
  EXPECT_EQ(rules.findings()[0].code, "E-RULE-UNKNOWN");
  EXPECT_TRUE(rules.findings()[0].place.file.empty());  // where the rule is, not line 3
}
