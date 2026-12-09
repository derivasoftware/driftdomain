// What the rule language finds, said with what it is about and, when it knows, where it sits (DS-1016, DS-1019).
#include <gtest/gtest.h>

#include "drift/dd/store/rules/RuleFinding.hpp"

using drift::dd::store::rules::RuleFinding;

TEST(TestRuleFinding, IsSaidAboutAFormulaAndSitsWhereItIsToldOrNowhere) {
  const RuleFinding about{"E-RULE-RESERVED", "p@m::name", "p@m::name takes the name 'name'"};
  EXPECT_EQ(about.subject, "p@m::name");
  EXPECT_TRUE(about.at.empty());
  EXPECT_EQ(about.part.index, -1);
  EXPECT_TRUE(about.place.file.empty());
  const RuleFinding part{"E-RULE-UNKNOWN", "p@m::r", "m", "", {"holds", 2}};
  EXPECT_EQ(part.part.key, "holds");
  EXPECT_EQ(part.part.index, 2);
  const RuleFinding broken{"E-RULE-BROKEN", "p@m::r", "m", "p@m::C"};
  EXPECT_EQ(broken.at, "p@m::C");
}
