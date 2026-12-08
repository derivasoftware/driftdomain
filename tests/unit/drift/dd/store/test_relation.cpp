#include <gtest/gtest.h>

#include <vector>

#include "drift/dd/store/Relation.hpp"

using drift::dd::store::Relation;

TEST(TestRelation, IndexesItsPairsBothWays) {
  Relation r;
  r.add(0, 1);
  r.add(0, 2);
  r.add(3, 1);
  EXPECT_EQ(r.targets(0), (std::vector<int>{1, 2}));
  EXPECT_EQ(r.sources(1), (std::vector<int>{0, 3}));
  EXPECT_EQ(r.rows.size(), 3u);
}

TEST(TestRelation, ReachesNothingFromWhatItDoesNotHold) {
  const Relation r;
  EXPECT_TRUE(r.targets(7).empty());
  EXPECT_TRUE(r.sources(7).empty());
}
