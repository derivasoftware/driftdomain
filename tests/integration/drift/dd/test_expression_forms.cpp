// The expression forms of DS-973, each through dd check end to end: tests/fixtures/engine/forms gives one check per
// form over three items (a writes said and tags, b writes tags only, c writes nothing); each test reads its own code.
#include <gtest/gtest.h>

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"

namespace fs = std::filesystem;

class TestExpressionForms : public ::testing::Test {
 public:
  /// The messages of one code's findings, in the order dd check writes them.
  static std::vector<std::string> messages(const std::string& code) {
    const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "forms";
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(drift::dd::Commands::run({"check", (dir / "domain").string(), (dir / "forms.instances.json").string()}, out, err), 0)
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

TEST_F(TestExpressionForms, UniqueGivesEachMemberOnceSorted) {
  EXPECT_EQ(messages("W-UNIQUE"), (std::vector<std::string>{"a says a|b once each"}));
}

TEST_F(TestExpressionForms, FirstOfAListGivesItsFirstValueAndNothingForAnEmptyList) {
  EXPECT_EQ(messages("W-FIRST-OF-LIST"), (std::vector<std::string>{"a is tagged z first", "b is tagged z first"}));
}

TEST_F(TestExpressionForms, FirstWhereGivesTheFirstMemberThatPassesAndNothingWhenNoneDoes) {
  EXPECT_EQ(messages("W-FIRST-WHERE"), (std::vector<std::string>{"a has y as its first tag other than z"}));
}

TEST_F(TestExpressionForms, IfGivesOneSideAndNeverEvaluatesTheOther) {
  EXPECT_EQ(messages("W-IF"), (std::vector<std::string>{"a says b, a ,, b", "b says nothing", "c says nothing"}));
}

TEST_F(TestExpressionForms, MembersGivesAnEnumsValuesInTheOrderDeclared) {
  EXPECT_EQ(messages("W-MEMBERS"), (std::vector<std::string>{"a may be red|green|blue"}));
}
