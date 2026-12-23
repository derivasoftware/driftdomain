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

TEST(TestDesignRules, EveryWayADiagnosticReachesAConceptSilencesIt) {
  ASSERT_EQ(of(kRef), kSilent);
  // a diagnostic over a trait of it, of the domain and of the top of a file, its own and an ancestor's
  const std::string trait = "trait t {\n  attribute a: text\n}\n";
  const std::string written = "diagnostic W-T : warning { for t x holds written(x.a) message \"m\" }\n";
  EXPECT_EQ(of("trait t", trait + written), Warnings{});
  EXPECT_EQ(of("trait t", written, "static", trait), Warnings{});
  EXPECT_EQ(of("", "entity p : static {\n  trait t\n}\n" + trait + written, "p"), Warnings{});
  // an ancestor's
  EXPECT_EQ(of("", "entity p : static {\n}\ndiagnostic W-A : warning { for p x message \"m\" }", "p"), Warnings{});
  // a diagnostic's for: the kind, a cycle, a group; with no for, what it ranges over
  EXPECT_EQ(of(kRef, "diagnostic W-A : warning { for c x where count(x.r) = 0 message \"m\" }"), Warnings{});
  EXPECT_EQ(of(kRef, "diagnostic W-A : warning { for cycle x in r of c message \"m\" }"), Warnings{});
  EXPECT_EQ(of(kRef, "diagnostic W-A : warning { for group g of c x by x.name message \"m\" }"), Warnings{});
  EXPECT_EQ(of(kRef, "diagnostic W-A : warning { holds x is c message \"m\" }"), Warnings{});
}

TEST(TestDesignRules, ADiagnosticThatOnlyReadsAConceptDoesNotReachIt) {
  const std::string other = "entity o : static {\n}\n";
  EXPECT_EQ(of(kRef, other + "diagnostic W-A : warning { for o x holds y is c message \"m\" }"), kSilent);
  EXPECT_EQ(of(kRef, "entity o : c {\n}\ndiagnostic W-O : warning { for o x message \"m\" }\n"), kSilent);  // a descendant's is not its own
}

TEST(TestDesignRules, AnyMarkedAncestorIsToldOfAndAnUnmarkedOneIsNot) {
  const std::string about = "diagnostic W-C : warning { for c x message \"m\" }\n";
  EXPECT_EQ(of("", about + "entity p : static {\n}", "p"), Warnings{});
  EXPECT_EQ(of("", about + "diagnostic W-G : warning { for g x message \"m\" }\nentity p : g {\n}\nentity g : static concept \"a g\" {\n}", "p"),
            Warnings{"in.dd:2: concept c breaks rule concept-stands-by-itself: A concept inherits from no other concept (b = g)"});
  // a concept of another domain is named with it
  EXPECT_EQ(of("", about, "e:g", "domain e {\n  entity g : static concept \"a g\" { }\n  diagnostic W-G : warning { for g x message \"m\" }\n}\n"),
            Warnings{"in.dd:2: concept c breaks rule concept-stands-by-itself: A concept inherits from no other concept (b = e:g)"});
  // parents in a loop, which the engine refuses, still end here
  const Json loop = Json::parse(R"({"domains":[{"name":"d","entities":[{"name":"a","parent":"b","concept":true,"meaning":"m"},{"name":"b","parent":"a"}]}]})");
  EXPECT_EQ(said(loop), Warnings{"concept a breaks rule concept-is-diagnosed: Some diagnostic is about each concept, its own or inherited"});
}
