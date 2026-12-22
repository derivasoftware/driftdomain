// RuleViews (DS-1076): a domain's checks as the scene's logic layer, and dd check's findings as their breaches.
#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"
#include "drift/dd/Reported.hpp"
#include "drift/dd/RuleViews.hpp"

using drift::dd::Json;
using drift::dd::Reported;
using drift::dd::RuleViews;

class TestRuleViews : public ::testing::Test {
 protected:
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "checks": [
    {"code": "W-X", "for": [{"var": "a", "entity": "beasts.cat"}], "message": "{a} on cats"},
    {"code": "W-X", "for": [{"var": "e", "entity": "grounds.pen"}], "message": "{e} on pens"}]}]})");
  static Reported found(const std::string& code, const std::string& subject) {
    return Reported{drift::core::finding::Finding{code, drift::core::finding::SeverityId(0), "", {}, subject}, false};
  }
};

TEST_F(TestRuleViews, WritesEachCheckInItsModuleCoveringTheKindsItBinds) {
  const RuleViews views(ir, false);
  ASSERT_EQ(views.rules().size(), 2u);
  EXPECT_EQ(views.rules()[0].id, "zoo:W-X#1");
  EXPECT_EQ(views.rules()[0].kind, "diagnostic");
  EXPECT_FALSE(views.rules()[0].decided);  // there was nothing to run it over
  EXPECT_EQ(views.rules()[1].scope, "zoo:grounds");
  EXPECT_EQ(views.rules()[1].covers, (std::vector<std::string>{"zoo:grounds.pen"}));
}

TEST_F(TestRuleViews, PutsAFindingOnTheCheckOfItsCodeThatCoversItsSubjectsKindAndNoneWithoutACheck) {
  RuleViews views(ir, true);
  const Json instances = Json::parse(R"({"instances": [{"kind": "zoo:grounds.pen", "name": "p"}]})");
  views.breach({found("W-X", "zoo:p"), found("E-ATTR-UNKNOWN", "zoo:p")}, instances);
  EXPECT_TRUE(views.rules()[0].breaches.empty());
  ASSERT_EQ(views.rules()[1].breaches.size(), 1u);
  EXPECT_EQ(views.rules()[1].breaches[0].node, "zoo:grounds.pen");
}

/// A rule of the design carries what was decided of it, on the boxes of its own domain (REQ-01790-1).
TEST_F(TestRuleViews, GivesARuleOfTheDesignItsStateBesideTheDiagnostics) {
  const Json document = drift::dd::Reader::documentOf({{"pets.dd", R"(domain pets {
  entity dog : static { attribute name: text }
  entity cat : static { }
  diagnostic E-DOG : error { for dog d holds d.name matches ".+" message "{d} has no name" }
  rule kinds-have-attributes {
    title: Every kind has an attribute
    for entity e
    holds e items a
  }
}
)"}}, true);
  const RuleViews views(document, false);
  ASSERT_EQ(views.rules().size(), 2u);  // the metadomain's rules speak of concepts, and this domain has none
  const drift::core::scene::RuleView& rule = views.rules()[0];
  EXPECT_EQ(rule.id, "pets:rule:kinds-have-attributes");
  EXPECT_EQ(rule.kind, "rule");
  EXPECT_TRUE(rule.decided);
  EXPECT_EQ(rule.level, "error");
  EXPECT_EQ(rule.lines, (std::vector<std::pair<std::string, std::string>>{{"for", "entity e"}, {"holds", "e items a"}}));
  std::set<std::string> on;
  for (const auto& reach : rule.applies) on.insert(reach.node);
  EXPECT_EQ(on, (std::set<std::string>{"pets:cat", "pets:dog"}));
  ASSERT_EQ(rule.breaches.size(), 1u);
  EXPECT_EQ(rule.breaches[0].node, "pets:cat");
  EXPECT_EQ(rule.breaches[0].line, 3);
}
