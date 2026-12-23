// The expression forms of DS-973, each through dd check end to end: tests/fixtures/engine/forms gives one check per
// form over three items (a writes said and tags, b writes tags only, c writes nothing); each test reads its own code.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestExpressionForms : public ::testing::Test {
 public:
  /// The messages of one code's findings, in the order dd check writes them.
  static std::vector<std::string> messages(const std::string& code) {
    const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "forms";
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(support::EngineCheck::run({(dir / "domain").string(), (dir / "forms.instances.json").string()}, out, err), 0)
        << err.str();
    const drift::dd::Json written = drift::dd::Json::parse(out.str());  // kept: the loop reads into it
    std::vector<std::string> found;
    for (const auto& f : written.at("findings"))
      if (f.at("code") == code) found.push_back(f.at("message").get<std::string>());
    return found;
  }
};

TEST_F(TestExpressionForms, SplitCutsATextAtItsSeparatorTrimsEachPartAndDropsTheEmptyOnes) {
  EXPECT_EQ(messages("W-SPLIT"), (std::vector<std::string>{"a splits into b|a|b"}));
}

TEST_F(TestExpressionForms, SplitOutsideQuotesCutsOnlyAtASeparatorOutsideDoubleQuotes) {
  // a's claims are `holds x == "a;b"; never y`: the ; between the quotes is no cut (DS-1088)
  EXPECT_EQ(messages("W-SPLIT-QUOTED"), (std::vector<std::string>{"a claims holds x == \"a;b\"|never y"}));
}

TEST_F(TestExpressionForms, UniqueGivesEachMemberOnceSorted) {
  EXPECT_EQ(messages("W-UNIQUE"), (std::vector<std::string>{"a says a|b once each"}));
}

TEST_F(TestExpressionForms, FirstOfAListGivesItsFirstValueAndNothingForAnEmptyList) {
  EXPECT_EQ(messages("W-FIRST-OF-LIST"), (std::vector<std::string>{"a is tagged z first", "b is tagged z first"}));
}

TEST_F(TestExpressionForms, FirstWhereGivesTheFirstMemberThatPassesAndNothingWhenNoneDoes) {
  EXPECT_EQ(messages("W-FIRST-WHERE"), (std::vector<std::string>{"a has y as its first tag other than z"}));
}

TEST_F(TestExpressionForms, CountWhereCountsTheMembersThatPassAndNotOneThatReadsAnAbsent) {
  // a: x, y = 1, z = 2; b: x. A record with no default is required; one that writes none is not left as 1 (DS-1052)
  EXPECT_EQ(messages("W-COUNT-WHERE"), (std::vector<std::string>{"a takes 1 to 3, 1 left as 1", "b takes 1 to 1, 0 left as 1"}));
}

TEST_F(TestExpressionForms, WrittenOfARecordsFieldHoldsWhenTheRecordWritesIt) {
  // a's y writes default 1, the first that does; b's x writes none (DS-1052)
  EXPECT_EQ(messages("W-WRITTEN-FIELD"), (std::vector<std::string>{R"(a writes a default first in {"default":"1","name":"y"})"}));
}

TEST_F(TestExpressionForms, IfGivesOneSideAndNeverEvaluatesTheOther) {
  EXPECT_EQ(messages("W-IF"), (std::vector<std::string>{"a says b, a ,, b", "b says nothing", "c says nothing"}));
}

TEST_F(TestExpressionForms, MembersGivesAnEnumsValuesInTheOrderDeclared) {
  EXPECT_EQ(messages("W-MEMBERS"), (std::vector<std::string>{"a may be red|green|blue"}));
}

TEST_F(TestExpressionForms, EachGivesOneKeyOfEveryRecordAndAnEmptyTextWhereARecordWritesNone) {
  // a's x and z write a type, y none; b's x none; c has no records (DS-958)
  EXPECT_EQ(messages("W-EACH"), (std::vector<std::string>{"a takes string||map<int,int>", "b takes ", "c takes "}));
}

TEST_F(TestExpressionForms, UnqualifiedDropsEveryQualifierAndEverySpaceAsDsComparesTwoSignatures) {
  // std::vector< ns::Thing >: the qualifiers inside the template go too (ds's WrittenType::unqualified, DS-958)
  EXPECT_EQ(messages("W-UNQUALIFIED"), (std::vector<std::string>{"a is vector<Thing>"}));
}

TEST_F(TestExpressionForms, MemberFindsTheNearestDeclarationAlongTheRefAndReadsWhatItWrites) {
  // Derived's own go before Base's; stay its own; run has two overloads in Base, so none; none is held by nobody.
  // Solo's run is its one overload. written(m.returns) reads the instance member() binds (DS-958). Twin's two bases
  // both declare tie: the first written, Left, wins, as ds's Resolver climbs bases, though Right has the lower id
  EXPECT_EQ(messages("W-MEMBER"), (std::vector<std::string>{"Derived wants Want.go: Derived.go gives long",
                                                            "Derived wants Want.stay: Derived.stay gives bool",
                                                            "Solo wants Want.run: Solo.run(int) gives void",
                                                            "Twin wants Want.tie: Left.tie gives left"}));
}

TEST_F(TestExpressionForms, MemberByANameTakesTheOneOverloadAndNoneOfTwo) {
  // Base holds run(int) and run(int,int), and Derived finds them through Base: two, so none (Resolver::member)
  EXPECT_EQ(messages("W-MEMBER-NAMED"), (std::vector<std::string>{"Solo runs Solo.run(int)"}));
}

// the whole document dd check writes over the fixture is forms.findings.json, the golden the generated store is held
// to (VER-00951-1): an engine change that moves a finding shows here, not as a generated mismatch alone
TEST_F(TestExpressionForms, TheEnginesWholeDocumentIsTheGoldenTheGeneratedStoreIsHeldTo) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "forms";
  std::ostringstream out;
  std::ostringstream err;
  ASSERT_EQ(support::EngineCheck::run({(dir / "domain").string(), (dir / "forms.instances.json").string()}, out, err), 0)
      << err.str();
  std::ifstream golden(dir / "forms.findings.json", std::ios::binary);
  std::ostringstream expected;
  expected << golden.rdbuf();
  EXPECT_EQ(out.str(), expected.str());
}

// first of a ref's set is refused at load, named, as the generator refuses it: a set has no order a reader can see,
// and first(x in S where e) is the ordered form (DS-1056). It was typed an entity and was always absent.
TEST_F(TestExpressionForms, FirstOfARefsSetIsRefusedAtLoadNamed) {
  const fs::path dir(DD_ENGINE_FIXTURES);
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(support::EngineCheck::run({(dir / "refused" / "first-of-a-set.ir.json").string(), (dir / "empty.json").string()}, out, err), 2);
  EXPECT_EQ(err.str(), "dd: diagnostic W-FIRST-PARENT values f: first takes a list, not a set: write first(x in S where ...)\n");
}
