#include <gtest/gtest.h>

#include "drift/dd/Relation.hpp"

using drift::dd::Relation;

TEST(TestRelation, IndexesItsPairsBothWays) {
  Relation r;
  r.add(0, 1);
  r.add(0, 2);
  r.add(3, 1);
  ASSERT_NE(r.forward(0), nullptr);
  EXPECT_EQ(*r.forward(0), (std::vector<int>{1, 2}));
  EXPECT_EQ(*r.backward(1), (std::vector<int>{0, 3}));
  EXPECT_EQ(r.pairs().size(), 3u);
}

TEST(TestRelation, ReachesNothingFromWhatItDoesNotHold) {
  const Relation r;
  EXPECT_EQ(r.forward(7), nullptr);
  EXPECT_EQ(r.backward(7), nullptr);
}
