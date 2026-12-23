// dd check of a domain with no data (DS-1379, REQ-01786-1): every name its logic reads that does not exist, at its place, and
// the warnings of its concepts, which do not fail.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"
#include "support/Scratch.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::Reader;

namespace {

/// What dd check says of a domain written in in.dd, alone in a folder, and its exit.
std::string check(const std::string& text, int& out_exit) {
  const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
  const fs::path folder = support::Scratch::own() / (std::string("dd-") + test->test_suite_name() + "-" + test->name());
  support::Scratch::writeAt(folder / "in.dd", text);
  std::ostringstream out, err;
  out_exit = Commands::run({"check", folder.string()}, out, err);
  fs::remove_all(folder);
  EXPECT_TRUE(out_exit == 2 || err.str().empty()) << err.str();
  return out_exit == 2 ? err.str() : out.str();
}

}  // namespace

TEST(TestDdCheckDomain, EveryUnknownNameIsToldAtItsPlaceAndFails) {
  int exit = 0;
  EXPECT_EQ(check("domain d {\n  entity order : static { attribute total: int }\n  diagnostic W-A : warning {\n    for order o\n    where o.totl > 1, o.nmae = \"x\"\n    message \"{o}\"\n  }\n"
                  "  diagnostic W-B : warning { for order o where o.lines > 1 message \"{o}\" }\n}\n", exit),
            "error: in.dd:3: diagnostic W-A where: d:order has no attribute, ref or inverse totl\n"
            "error: in.dd:3: diagnostic W-A where: d:order has no attribute, ref or inverse nmae\n"
            "error: in.dd:8: diagnostic W-B where: d:order has no attribute, ref or inverse lines\n");
  EXPECT_EQ(exit, 1);
  EXPECT_NE(check("domain d {\n  entity {\n}\n", exit).find("in.dd:2:"), std::string::npos);  // a refusal of dd read
  EXPECT_EQ(exit, 2);
}

TEST(TestDdCheckDomain, ANameADescendantHasIsTaken) {
  int exit = 1;
  EXPECT_EQ(check("domain d {\n  trait t { attribute n: int }\n  entity base : static { ref to -> base [0..*] inverse from }\n  entity order : base { trait t attribute total: int }\n"
                  "  diagnostic W-A : warning { for base b where b.total > 1, b.n > 1, count(b.from) > 0 message \"{b}\" }\n}\n", exit), "");
  EXPECT_EQ(exit, 0);
}

TEST(TestDdCheckDomain, TheWarningsOfTheConceptsDoNotFail) {
  int exit = 1;
  EXPECT_NE(check("domain d {\n  entity c : static concept { }\n}\n", exit).find("warning: in.dd:2: concept c breaks rule concept-has-a-meaning"), std::string::npos);
  EXPECT_EQ(exit, 0);
}

TEST(TestDdCheckDomain, DriftdomainsOwnDomainHasNothingWrong) {
  std::ostringstream out, err;
  EXPECT_EQ(Commands::run({"check", DD_METADOMAIN}, out, err), 0);
  EXPECT_EQ(out.str() + err.str(), "");
}

// REQ-01795-1: dd check takes a domain alone; what its diagnostics find in instances, its generated code says
TEST(TestDdCheckDomain, InstancesAfterTheDomainAreRefused) {
  std::ostringstream out, err;
  EXPECT_EQ(Commands::run({"check", DD_METADOMAIN, "instances.json"}, out, err), 2);
  EXPECT_EQ(out.str(), "");
  EXPECT_NE(err.str().find("no instances: what a domain's diagnostics find in its instances, its generated code says"), std::string::npos) << err.str();
}

// ---- one-name (REQ-01821-1): two names that would be one in the generated code

TEST(TestDdCheckOneName, TwoEntitiesOrEnumsOfOneNameAreRefusedWhereverTheyAre) {
  int exit = 0;
  EXPECT_EQ(check("domain d {\n  module orders { entity item : static { } }\n  module stock { entity item : static { } }\n  enum Item { x }\n}\n", exit),
            "error: in.dd:3: one-name: entity stock.item and entity orders.item (in.dd:2) are both item in the generated code; rename one\n"
            "error: in.dd:4: one-name: enum Item and entity orders.item (in.dd:2) are Item and item, too alike, in the generated code; rename one\n");
  EXPECT_EQ(exit, 1);
}

TEST(TestDdCheckOneName, TwoMembersOfAnEntityAreRefusedInheritedOnesToo) {
  int exit = 0;
  EXPECT_EQ(check("domain d {\n  entity base : static { attribute unit-price: int? }\n  entity order : base {\n    attribute lines: int?\n    attribute unit_price: int?\n    ref base -> base [0..1] : of inverse unit-price_\n"
                  "    ref lines -> order [0..*] : of\n  }\n}\n", exit),
            "error: in.dd:5: one-name: attribute unit_price and attribute unit-price (in.dd:2) are both unit_price in the generated code; rename one\n"
            "error: in.dd:6: one-name: inverse unit-price_ and attribute unit-price (in.dd:2) of entity base are unit_price_ and unit_price, too alike, in the generated code; rename one\n"
            "error: in.dd:7: one-name: ref lines and attribute lines (in.dd:4) of entity order are both lines in the generated code; rename one\n");
  EXPECT_EQ(exit, 1);
}

TEST(TestDdCheckOneName, TwoValuesOfAnEnumAreRefusedAndTheSameValueOfTwoIsNot) {
  int exit = 0;
  EXPECT_EQ(check("domain d {\n  enum state { on-hold, on_hold }\n  enum mark { on-hold }\n  entity order : static { attribute state: state? attribute mark: mark? }\n}\n", exit),
            "error: in.dd:2: one-name: value on_hold and value on-hold (in.dd:2) of enum state are both on_hold in the generated code; rename one\n");
  EXPECT_EQ(exit, 1);
}

TEST(TestDdCheckOneName, OneInverseOfSeveralRefsAWordALanguageKeepsAndAMemberNamedAsItsTypeAreNone) {
  int exit = 1;
  EXPECT_EQ(check("domain d {\n  enum status { open }\n  entity class : static { attribute status: status? attribute class: text? }\n"
                  "  entity a : static { ref to -> class [0..1] : of inverse from }\n  entity b : static { ref to -> class [0..1] : of inverse from }\n}\n", exit), "");
  EXPECT_EQ(exit, 0);
}

TEST(TestDdCheckOneName, AnEntityCalledTextIsTakenWithItsAttributeCalledSoAndMeetsAnother) {
  int exit = 1;
  EXPECT_EQ(check("domain d {\n  enum mark { cold }\n  entity text : static { attribute text: text? attribute mark: mark? }\n}\n", exit), "");
  EXPECT_EQ(exit, 0);
  const std::string said = check("domain d {\n  module a { entity text : static { } }\n  module b { entity text : static { } }\n}\n", exit);
  EXPECT_NE(said.find("one-name: entity b.text and entity a.text"), std::string::npos) << said;
  EXPECT_EQ(exit, 1);
}
