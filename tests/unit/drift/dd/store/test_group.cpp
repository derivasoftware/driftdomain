#include <gtest/gtest.h>

#include "drift/dd/store/Group.hpp"

using drift::dd::store::Group;

TEST(TestGroup, ANewGroupIsAtNoInstanceAndHoldsNothing) {
  const Group g;
  EXPECT_EQ(g.at, -1);
  EXPECT_TRUE(g.ids.empty());
  EXPECT_TRUE(g.names.empty());
}
