#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/DesignRules.hpp"
#include "drift/dd/Reader.hpp"

using drift::dd::DesignRules;
using drift::dd::Json;
using drift::dd::Reader;

namespace {

using Warnings = std::vector<std::string>;

/// What the metadomain's rules say of a document, none of it failing.
Warnings said(const Json& document) {
  Warnings out;
  for (const auto& told : DesignRules::metadomain(document)) {
    EXPECT_FALSE(told.fails) << told.text;
    out.push_back(told.text);
  }
  return out;
}

/// The warnings of a domain d whose concept c holds `body`, with `rest` beside it in the domain and `top` after it.
Warnings of(const std::string& body, const std::string& rest = "", const std::string& base = "static", const std::string& top = "") {
  return said(Reader::documentOf(
      {{"in.dd", "domain d {\n  entity c : " + base + " concept \"a c\" {\n" + body + "\n  }\n" + rest + "\n}\n" + top}}));
}

const Warnings kSilent = {"in.dd:2: concept c breaks rule concept-is-diagnosed: Some diagnostic is about each concept, its own or inherited"};
const std::string kRef = "ref r -> c [0..*] : names";

}  // namespace

TEST(TestDesignRules, EveryWayACheckOrARuleReachesAConceptSilencesIt) {
  ASSERT_EQ(of(kRef), kSilent);
  // a rule of its own
  EXPECT_EQ(of("attribute a: text { rule written(a) }"), Warnings{});
  EXPECT_EQ(of(kRef + " { rule no-cycle(r) }"), Warnings{});
  // a trait's, of the domain and of the top of a file, its own and an ancestor's
  const std::string trait = "trait t {\n  attribute a: text\n  rule written(a)\n}\n";
  EXPECT_EQ(of("trait t", trait), Warnings{});
  EXPECT_EQ(of("trait t", "", "static", trait), Warnings{});
  EXPECT_EQ(of("", "entity p : static {\n  trait t\n}\n" + trait, "p"), Warnings{});
  // an ancestor's rule, and an ancestor's check
  EXPECT_EQ(of("", "entity p : static {\n  attribute a: text { rule written(a) }\n}", "p"), Warnings{});
  EXPECT_EQ(of("", "entity p : static {\n}\ncheck W-A : warning { for p x message \"m\" }", "p"), Warnings{});
  // a check's for: the kind, a cycle, a group; with no for, what it ranges over
  EXPECT_EQ(of(kRef, "check W-A : warning { for c x where empty(x.r) message \"m\" }"), Warnings{});
  EXPECT_EQ(of(kRef, "check W-A : warning { for cycle x in r of c message \"m\" }"), Warnings{});
  EXPECT_EQ(of(kRef, "check W-A : warning { for group g of c x by x.name message \"m\" }"), Warnings{});
  EXPECT_EQ(of(kRef, "check W-A : warning { always any(c x) message \"m\" }"), Warnings{});
  // a rule an attribute a layer adds brings
  EXPECT_EQ(of(kRef, "", "static", "layer l uses d {\n  extend d:c {\n    attribute z: text { rule written(z) }\n  }\n}\n"), Warnings{});
}

TEST(TestDesignRules, ACheckThatOnlyReadsAConceptDoesNotReachIt) {
  const std::string other = "entity o : static {\n}\n";
  EXPECT_EQ(of(kRef, other + "check W-A : warning { for o x where any(c y) message \"m\" }"), kSilent);
  EXPECT_EQ(of(kRef, "entity o : c {\n  attribute a: text { rule written(a) }\n}\n"), kSilent);  // a descendant's rule is not its own
}

TEST(TestDesignRules, AnyMarkedAncestorIsToldOfAndAnUnmarkedOneIsNot) {
  const std::string rule = "attribute a: text { rule written(a) }";
  EXPECT_EQ(of(rule, "entity p : static {\n}", "p"), Warnings{});
  EXPECT_EQ(of(rule, "entity p : g {\n}\nentity g : static concept \"a g\" {\n  attribute b: text { rule written(b) }\n}", "p"),
            Warnings{"in.dd:2: concept c breaks rule concept-stands-by-itself: A concept inherits from no other concept (b = g)"});
  // a concept of another domain is named with it
  EXPECT_EQ(of(rule, "", "e:g", "domain e {\n  entity g : static concept \"a g\" {\n    attribute b: text { rule written(b) }\n  }\n}\n"),
            Warnings{"in.dd:2: concept c breaks rule concept-stands-by-itself: A concept inherits from no other concept (b = e:g)"});
  // parents in a loop, which the engine refuses, still end here
  const Json loop = Json::parse(R"({"domains":[{"name":"d","entities":[{"name":"a","parent":"b","concept":true,"meaning":"m"},{"name":"b","parent":"a"}]}]})");
  EXPECT_EQ(said(loop), Warnings{"concept a breaks rule concept-is-diagnosed: Some diagnostic is about each concept, its own or inherited"});
}
