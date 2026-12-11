// DomainHints (DS-1045): what dd tells driftcore's ladder about a domain's keys.
#include <gtest/gtest.h>

#include "MeaningFixture.hpp"
#include "drift/dd/DomainFacts.hpp"
#include "drift/dd/DomainHints.hpp"

using drift::dd::DomainHints;

class TestDomainHints : public ::testing::Test {};

TEST_F(TestDomainHints, NamesADeclarationByTheLastPartOfItsKey) {
  const DomainHints hints;
  EXPECT_EQ(hints.name("driftspec:structure.box.language", "attribute"), "language");
  EXPECT_EQ(hints.name("driftspec:structure.box", "entity"), "box");
  EXPECT_EQ(hints.name("d:check:W-X", "check"), "W-X");
  EXPECT_EQ(hints.name("d", "domain"), "d");
}

TEST_F(TestDomainHints, GivesNoLineageAndRelatesAKindToItself) {
  const DomainHints hints;
  EXPECT_EQ(hints.lineage("d:box", "entity"), "");
  EXPECT_TRUE(hints.related("attribute", "attribute"));
  EXPECT_FALSE(hints.related("attribute", "ref"));
}

TEST_F(TestDomainHints, SaysAKindDerivesFromTheKindsUpItsInheritsChainInTheVersionAfter) {
  const auto after = drift::dd::DomainFacts::of(MeaningFixture::read("merge-after.json"), "");
  const DomainHints hints(after);
  EXPECT_TRUE(hints.inheritsFrom("d:crate", "d:box"));
  EXPECT_FALSE(hints.inheritsFrom("d:box", "d:crate"));
  EXPECT_FALSE(hints.inheritsFrom("d:crate", "d:sack"));
  EXPECT_FALSE(DomainHints().inheritsFrom("d:crate", "d:box"));  // no version after: nothing derives
}
