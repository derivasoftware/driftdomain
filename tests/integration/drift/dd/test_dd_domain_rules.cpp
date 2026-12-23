// The rules of a domain's own design (DS-1379, REQ-01785-1): written and decided as DriftSpec's, over the metadomain's kinds,
// by dd check, with no instance.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::Reader;

namespace {

/// What dd check says of a domain written in in.dd, alone in a folder, and its exit.
std::string check(const std::string& text, int& out_exit) {
  const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
  const fs::path folder = fs::temp_directory_path() / (std::string("dd-") + test->test_suite_name() + "-" + test->name());
  fs::create_directories(folder);
  std::ofstream(folder / "in.dd", std::ios::binary) << text;
  std::ostringstream out, err;
  out_exit = Commands::run({"check", folder.string()}, out, err);
  fs::remove_all(folder);
  EXPECT_TRUE(out_exit == 2 || err.str().empty()) << err.str();
  return out_exit == 2 ? err.str() : out.str();
}

/// A domain with a requirement linked to what is tagged test by a ref it inherits, by one of a union and by a layer's;
/// `rules` stand at line 16.
std::string shop(const std::string& rules) {
  return R"dd(domain shop {
  tag test "what the tests write"
  entity module : static {
  }
  entity testcase : static {
    tags test
  }
  entity any-order : static abstract {
    ref proved-by -> testcase [0..*]
  }
  entity requirement : any-order {
    ref applies-to -> module [0..*]
    ref checked-by -> testcase | module [0..*]
  }
  entity suite : static { ref holds -> testcase [0..*] }
)dd" + rules + "\n}\n";
}

const std::string kNever = R"dd(  rule requirement-never-to-test {
    title: A requirement is never linked to anything tagged test
    for ref r
    where requirement items r
    never r target x, x tagged test
  })dd";

}  // namespace

TEST(TestDdDomainRules, ARequirementIsNeverLinkedToWhatIsTaggedTest) {
  int exit = 0;
  const std::string breaks = " breaks rule requirement-never-to-test: A requirement is never linked to anything tagged test (x = testcase)\n";
  // the suite's ref to a testcase is no requirement's
  EXPECT_EQ(check(shop(kNever), exit), "error: in.dd:9: ref any-order.proved-by" + breaks + "error: in.dd:13: ref requirement.checked-by" + breaks);
  EXPECT_EQ(exit, 1);
  // a ref to any kind reaches what is tagged, and so does a relation a layer gives it
  const std::string any = "domain d {\n  tag test \"t\"\n  entity c : static { tags test }\n  entity requirement : static { ref to -> * [0..*] }\n" + kNever + "\n}\n";
  EXPECT_EQ(check(any, exit), "error: in.dd:4: ref requirement.to breaks rule requirement-never-to-test: A requirement is never linked to anything tagged test (x = c)\n");
  const std::string layer = "domain d {\n  tag test \"t\"\n  entity c : static { tags test }\n  entity requirement : static { }\n" + kNever +
                            "\n}\nlayer l uses d {\n  relation proves : traces { from d:requirement to d:c }\n}\n";
  const std::string told = check(layer, exit);
  EXPECT_NE(told.find("ref requirement.proves@l breaks rule requirement-never-to-test"), std::string::npos) << told;
  EXPECT_EQ(exit, 1);
}

TEST(TestDdDomainRules, HoldsIsBrokenByEachBindingWithNoAnswer) {
  int exit = 0;
  const std::string rule = "  rule every-entity-refers {\n    for entity e\n    where not e is abstract\n    holds e items r, r is ref\n  }";
  EXPECT_EQ(check(shop(rule), exit), "error: in.dd:3: entity module breaks rule every-entity-refers\nerror: in.dd:5: entity testcase breaks rule every-entity-refers\n");
  EXPECT_EQ(exit, 1);
  // what a construct writes, its name, and what it is written in
  const std::string fields = "  module m {\n    entity Bad : static { attribute n: int }\n    rule names { for entity|attribute e in m holds name(e) matches \"^[a-z]+$\" }\n"
                             "    rule whole { for attribute a never a.type = \"int\", a in Bad }\n  }";
  EXPECT_EQ(check(shop(fields), exit),
            "error: in.dd:17: entity m.Bad breaks rule names\nerror: in.dd:17: attribute m.Bad.n breaks rule whole\n");
}

TEST(TestDdDomainRules, ABrokenWarningIsToldAndPasses) {
  int exit = 1;
  const std::string rule = "  rule no-abstract {\n    severity: warning\n    for entity e\n    never e is abstract\n    note: a remark\n  }";
  EXPECT_EQ(check(shop(rule), exit), "warning: in.dd:8: entity any-order breaks rule no-abstract\n");
  EXPECT_EQ(exit, 0);
}

TEST(TestDdDomainRules, TheWarningsOfTheConceptsAreRulesOfTheMetadomain) {
  std::set<std::string> names;
  const Json document = Reader::document(Reader::files({DD_METADOMAIN}));  // named: what the loops read lives in it
  for (const Json& domain : document.at("domains"))
    for (const Json& rule : domain.value("rules", Json::array())) {
      names.insert(rule.at("name").get<std::string>());
      EXPECT_EQ(rule.at("severity"), rule.at("name").get<std::string>().rfind("concept-", 0) == 0 ? "warning" : "error");
    }
  EXPECT_EQ(names, (std::set<std::string>{"concept-has-a-meaning", "concept-stands-by-itself", "concept-is-diagnosed", "ref-names-entities", "base-is-an-entity"}));
  int exit = 1;
  EXPECT_EQ(check("domain d {\n  entity c : static concept { }\n}\n", exit),
            "warning: in.dd:2: concept c breaks rule concept-has-a-meaning: A concept says what it is, after its header\n"
            "warning: in.dd:2: concept c breaks rule concept-is-diagnosed: Some diagnostic is about each concept, its own or inherited\n");
  EXPECT_EQ(exit, 0);
}

TEST(TestDdDomainRules, ADomainThatKeepsItsRulesIsToldNothing) {
  int exit = 1;
  EXPECT_EQ(check(shop("  rule modules-refer-to-nothing { for ref r never module items r }"), exit), "");
  EXPECT_EQ(exit, 0);
}

TEST(TestDdDomainRules, ARuleThatNamesWhatDoesNotExistIsAnError) {
  int exit = 0;
  EXPECT_EQ(check(shop("  rule a { for thing t never t is abstract }"), exit), "error: in.dd:16: rule a ranges over 'thing', which is no kind of the language\n");
  EXPECT_EQ(exit, 1);
  EXPECT_NE(check(shop("  rule a { for ref r never r likes module }"), exit).find("in.dd:16: rule a names the relation 'likes'"), std::string::npos);
  EXPECT_NE(check(shop("  rule a { for ref r in nowhere never r target module }"), exit).find("in.dd:16: rule a ranges inside 'nowhere'"), std::string::npos);
  EXPECT_NE(check(shop("  rule a { for ref r never r target module.nowhere }"), exit).find("in.dd:16: rule a names 'module.nowhere'"), std::string::npos);
  // a name one letter from a declared one would be a variable, and the rule would speak of everything
  EXPECT_NE(check(shop("  rule a { for ref r never requiremnt items r, r is abstract }"), exit).find("reads requiremnt as a variable, as nothing is named so; is it requirement?"),
            std::string::npos);
  // a rule with no claim, with two, or written twice refuses the domain
  EXPECT_NE(check(shop("  rule a { for ref r }"), exit).find("in.dd:16:3: rule a says no claim"), std::string::npos);
  EXPECT_EQ(exit, 2);
  EXPECT_NE(check(shop("  rule a { for ref r never r is derived }\n  rule a { for ref r never r is derived }"), exit).find("duplicate rule a in domain shop"), std::string::npos);
}
