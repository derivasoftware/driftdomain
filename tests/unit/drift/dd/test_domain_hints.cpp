// DomainHints (DS-1045): what dd tells driftcore's ladder about a domain's keys.
#include <gtest/gtest.h>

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
