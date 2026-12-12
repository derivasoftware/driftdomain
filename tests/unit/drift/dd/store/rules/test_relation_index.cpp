// A relation of TableFacts by index (DS-1134): RelationSide gives each key's values in the order written, and
// RelationIndex settles what was written into both ways, its sources in the order of their names.
#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "drift/dd/store/rules/RelationIndex.hpp"
#include "drift/dd/store/rules/RelationSide.hpp"

using namespace drift::dd::store::rules;

namespace {
std::vector<int> listed(RelationSide::Span s) { return {s.first, s.second}; }
}  // namespace

TEST(TestRelationSide, GivesEachKeysValuesInTheOrderWritten) {
  RelationSide side;
  side.fill({{2, 7}, {0, 5}, {2, 3}, {0, 9}, {2, 7}});
  EXPECT_EQ(side.keys, (std::vector<int>{0, 2}));
  EXPECT_EQ(listed(side.of(0)), (std::vector<int>{5, 9}));
  EXPECT_EQ(listed(side.of(2)), (std::vector<int>{7, 3, 7}));  // as written, a repeat kept
}

TEST(TestRelationSide, GivesNothingForAKeyItDoesNotHold) {
  RelationSide side;
  side.fill({{1, 4}});
  EXPECT_TRUE(listed(side.of(0)).empty());
  EXPECT_TRUE(listed(side.of(3)).empty());
  EXPECT_TRUE(listed(side.of(-1)).empty());  // kNone's place, an unknown name
}

TEST(TestRelationSide, FilledWithNoPairsHoldsNoKey) {
  RelationSide side;
  side.fill({});
  EXPECT_TRUE(side.keys.empty());
  EXPECT_EQ(side.starts, (std::vector<std::size_t>{0}));
  EXPECT_TRUE(listed(side.of(0)).empty());
}

TEST(TestRelationIndex, SettlesWhatIsWrittenBothWaysAndItsHoldersByRank) {
  RelationIndex r;
  r.written = {{3, 1}, {0, 1}, {3, 2}};
  const std::vector<int> rank = {2, 3, 1, 0};  // the names' order: 3, 2, 0, 1
  r.settle(rank);
  EXPECT_TRUE(r.written.empty());
  EXPECT_EQ(listed(r.forward.of(3)), (std::vector<int>{1, 2}));
  EXPECT_EQ(listed(r.backward.of(1)), (std::vector<int>{3, 0}));  // its sources, as written
  EXPECT_EQ(r.holders, (std::vector<int>{3, 0}));
}
