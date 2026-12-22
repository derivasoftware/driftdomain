#include <gtest/gtest.h>

#include "drift/dd/DesignFacts.hpp"
#include "drift/dd/DesignLanguage.hpp"
#include "drift/dd/Reader.hpp"

using drift::dd::DesignFacts;
using drift::dd::Json;

namespace {

const Json& document() {
  static const Json kDocument = drift::dd::Reader::documentOf(
      {{"in.dd", "domain d {\n  tag red \"r\"\n  module m {\n    entity a : static concept \"x\" { tags red }\n    entity b : a { }\n  }\n}\n"}});
  return kDocument;
}

}  // namespace

TEST(TestDesignFacts, NamesWhatADomainDeclaresAndWhereItIsWritten) {
  const DesignFacts facts(document());
  const std::string a = facts.named("a", "d", {"m"}, false);
  ASSERT_FALSE(a.empty());
  EXPECT_EQ(facts.named("m.a", "d", {}, false), a);  // from the module it is in, and by its path from outside
  EXPECT_EQ(facts.named("a", "d", {}, false), "");
  EXPECT_TRUE(facts.holds(a));
  EXPECT_FALSE(facts.holds("nothing"));
  EXPECT_EQ(facts.kindSaid(a), "concept");
  EXPECT_EQ(facts.location(a).line, 4);
  const std::string b = facts.named("b", "d", {"m"}, false);
  EXPECT_EQ(facts.kindSaid(b), "entity");
  EXPECT_LT(facts.order(a), facts.order(b));
  EXPECT_FALSE(facts.named("red", "d", {}, true).empty());
}

TEST(TestDesignLanguage, KnowsTheKindsAndWhatEachRelationJoins) {
  const drift::dd::DesignLanguage language;
  EXPECT_TRUE(language.isKind("ref"));
  EXPECT_FALSE(language.isKind("order"));
  EXPECT_TRUE(language.joins("target", "ref", true));
  EXPECT_FALSE(language.joins("target", "entity", true));
  EXPECT_FALSE(language.isRelation("likes"));
  EXPECT_TRUE(language.declares("meaning"));
}

TEST(TestDesignNames, AnIdentityOfTheDesignIsItsOwnName) {
  const DesignFacts facts(document());
  const std::string a = facts.named("m.a", "d", {}, false);
  const drift::dd::DesignNames names(facts);
  EXPECT_EQ(names.resolve(a, ""), a);
  EXPECT_EQ(names.resolve("nothing", ""), "");
}

TEST(TestDesignPlaces, SaysWhereEachIsWritten) {
  const DesignFacts facts(document());
  EXPECT_EQ(drift::dd::DesignPlaces(facts).of(facts.named("m.b", "d", {}, false)).line, 5);
}

TEST(TestDesignOutput, KeepsEachBreach) {
  drift::dd::DesignOutput output;
  output.breach("r", {});
  output.speak("r", "nothing kept");
  ASSERT_EQ(output.breaches.size(), 1u);
  EXPECT_EQ(output.breaches[0].first, "r");
}
