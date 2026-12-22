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

TEST(TestRelation, SettledItGivesEachInstancesTargetsAndSourcesSortedEachOnce) {
  Relation r;
  r.add(1, 5);
  r.add(1, 3);
  r.add(1, 5);
  r.add(2, 3);
  r.settle();
  EXPECT_EQ(r.targets(1), (std::vector<int>{3, 5}));
  EXPECT_EQ(r.sources(3), (std::vector<int>{1, 2}));
  EXPECT_EQ(r.rows.size(), 4u);  // the pairs as written stay
}

TEST(TestRelation, TheInverseOfARefSeveralRelationsShareReadsThemAllSortedEachOnce) {
  Relation classes, modules;
  classes.add(4, 1);
  modules.add(2, 1);
  modules.add(4, 1);
  EXPECT_EQ(Relation::sources_of({&classes, &modules}, 1), (std::vector<int>{2, 4}));
  EXPECT_EQ(Relation::targets_of({&classes, &modules}, 4), (std::vector<int>{1}));
  EXPECT_TRUE(Relation::sources_of({&classes, &modules}, 9).empty());
}

TEST(TestRelation, ReservedItHoldsWhatItIsGivenAsBefore) {
  Relation r;
  r.reserve(64);
  r.add(1, 2);
  EXPECT_EQ(r.targets(1), (std::vector<int>{2}));
  EXPECT_GE(r.forward.bucket_count(), 64u);
}

TEST(TestRelation, SettledInOrderGivesATargetsInTheOrderLoadedEachOnce) {
  // DS-958: member() climbs bases as ds's Resolver does, in the order written, which targets' sort loses; settle()
  // keeps that order once, so a climb reads it in place
  Relation r;
  r.add(1, 7);
  r.add(2, 3);
  r.add(1, 4);
  r.add(1, 7);
  r.settle();
  EXPECT_EQ(r.targets(1), (std::vector<int>{4, 7}));
  EXPECT_EQ(r.inOrder(1), (std::vector<int>{7, 4}));
  EXPECT_TRUE(r.inOrder(9).empty());
}

TEST(TestRelation, OnePairMoreOrLessLeavesItSettled) {
  // DS-1363: a store edited pair by pair reads as one settled whole
  Relation r;
  r.add(1, 7);
  r.settle();
  r.relate(1, 4);
  r.relate(1, 4);  // again: once
  r.relate(0, 4);
  EXPECT_EQ(r.targets(1), (std::vector<int>{4, 7}));
  EXPECT_EQ(r.inOrder(1), (std::vector<int>{7, 4}));
  EXPECT_EQ(r.sources(4), (std::vector<int>{0, 1}));
  EXPECT_TRUE(r.holds(1, 4));
  r.unrelate(1, 4);
  r.unrelate(1, 9);  // none: nothing
  EXPECT_FALSE(r.holds(1, 4));
  EXPECT_EQ(r.targets(1), (std::vector<int>{7}));
  EXPECT_EQ(r.inOrder(1), (std::vector<int>{7}));
  EXPECT_EQ(r.sources(4), (std::vector<int>{0}));
  r.clear();
  EXPECT_TRUE(r.targets(1).empty() && r.sources(4).empty() && r.inOrder(1).empty() && r.rows.empty());
}
