// RuleViews (DS-1076): a domain's checks as the scene's logic layer, and dd check's findings as their breaches.
#include <gtest/gtest.h>

#include <vector>

#include "drift/dd/Json.hpp"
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
  const RuleViews views(ir);
  ASSERT_EQ(views.rules().size(), 2u);
  EXPECT_EQ(views.rules()[0].id, "zoo:W-X#1");
  EXPECT_EQ(views.rules()[1].scope, "zoo:grounds");
  EXPECT_EQ(views.rules()[1].covers, (std::vector<std::string>{"zoo:grounds.pen"}));
}

TEST_F(TestRuleViews, PutsAFindingOnTheCheckOfItsCodeThatCoversItsSubjectsKindAndNoneWithoutACheck) {
  RuleViews views(ir);
  const Json instances = Json::parse(R"({"instances": [{"kind": "zoo:grounds.pen", "name": "p"}]})");
  views.breach({found("W-X", "zoo:p"), found("E-ATTR-UNKNOWN", "zoo:p")}, instances);
  EXPECT_TRUE(views.rules()[0].breaches.empty());
  ASSERT_EQ(views.rules()[1].breaches.size(), 1u);
  EXPECT_EQ(views.rules()[1].breaches[0].node, "zoo:grounds.pen");
}
