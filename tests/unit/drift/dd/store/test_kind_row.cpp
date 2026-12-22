#include <gtest/gtest.h>

#include "drift/dd/store/KindRow.hpp"

TEST(TestKindRow, SaysItsParentAndWhetherAnInstanceMayBeOfIt) {
  const drift::dd::store::KindRow row{"t:special", 0, false};
  EXPECT_EQ(row.qname, "t:special");
  EXPECT_EQ(row.parent, 0);
  EXPECT_FALSE(row.abstract);
}
