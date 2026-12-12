// CheckText (DS-1076): a check of the IR read back as its clauses, for the scene's logic layer.
#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/CheckText.hpp"
#include "drift/dd/Json.hpp"

using drift::dd::CheckText;
using drift::dd::Json;

TEST(TestCheckText, WritesEachClauseOfACheckUnderItsKeywordInTheOrderDdWritesThem) {
  const Json check = Json::parse(R"({"code": "W-WALK-EMPTY", "for": [{"var": "d", "entity": "views.diagram"}],
    "where": {"op": "==", "l": {"path": ["d", "kind"]}, "r": {"enum": "walkthrough"}},
    "assert": {"mode": "never", "expr": {"call": "empty", "args": [{"path": ["d", "steps"]}]}},
    "values": {"n": {"lit": 2}}, "place": {"path": ["d"]}, "message": "{d} has no step"})");
  const std::vector<std::pair<std::string, std::string>> expected = {{"for", "views.diagram d"},
                                                                     {"where", "d.kind == walkthrough"},
                                                                     {"never", "empty(d.steps)"},
                                                                     {"values", "n: 2"},
                                                                     {"place at", "d"},
                                                                     {"message", "{d} has no step"}};
  EXPECT_EQ(CheckText::lines(check), expected);
}

TEST(TestCheckText, WritesABindingOverACollectionOrACycleAndAQuantifierWithItsCondition) {
  const Json check = Json::parse(R"({"for": [{"var": "c", "cycles": {"entity": "u.case", "ref": "inherits"}},
    {"var": "k", "in": {"call": "unknown", "args": [{"path": ["c"]}]}}], "message": ""})");
  EXPECT_EQ(CheckText::lines(check).front().second, "c in cycles of u.case by inherits, k in unknown(c)");
  const Json any = Json::parse(R"({"quant": "any", "var": "s", "in": {"path": ["d", "steps"]},
    "where": {"op": "not", "e": {"lit": "x"}}})");
  EXPECT_EQ(CheckText::expression(any), "any s in d.steps where not \"x\"");
  EXPECT_EQ(CheckText::expression(Json::parse(R"({"lit": ["a", {"enum": "b"}]})")), "[\"a\", b]");
}
