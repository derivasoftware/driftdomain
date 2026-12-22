#include <gtest/gtest.h>

#include "drift/dd/store/KeySet.hpp"

using drift::dd::store::KeySet;

// DS-1133: an instance's present and keys, by each name's number in the store's key table, as std::set's count answered
TEST(TestKeySet, CountsOneForAKeyItHoldsAndNoneForAnother) {
  KeySet keys;
  keys.insert(0);
  keys.insert(63);
  keys.insert(64);
  keys.insert(255);
  keys.insert(63);  // again: held once
  for (const int k : {0, 63, 64, 255}) EXPECT_EQ(keys.count(k), 1u) << k;
  for (const int k : {1, 62, 65, 128, 254}) EXPECT_EQ(keys.count(k), 0u) << k;
}

TEST(TestKeySet, HoldsKeysPastTheFirstTwoHundredAndFiftySix) {
  KeySet keys{256, 1000};
  EXPECT_EQ(keys.count(256), 1u);
  EXPECT_EQ(keys.count(1000), 1u);
  EXPECT_EQ(keys.count(257), 0u);
  EXPECT_EQ(keys.count(5000), 0u);  // past the words it allocated
}

TEST(TestKeySet, HoldsNoNameTheStoreDoesNotDeclare) {
  KeySet keys{-1, 3};
  EXPECT_EQ(keys.count(-1), 0u);
  EXPECT_EQ(keys.count(3), 1u);
  EXPECT_EQ(KeySet{}.count(0), 0u);
}

TEST(TestKeySet, AKeyErasedIsHeldNoMoreAndTheOthersStay) {
  KeySet keys{3, 4, 300};
  for (const int k : {3, 300, 9000, -1}) keys.erase(k);  // the last two: none held, nothing
  EXPECT_EQ(keys.count(3), 0u);
  EXPECT_EQ(keys.count(300), 0u);
  EXPECT_EQ(keys.count(4), 1u);
}

TEST(TestKeySet, GivesEachKeyItHoldsTheLowestFirst) {
  const KeySet keys{300, 63, 0, 64, 255};
  std::vector<int> given;
  keys.each([&](int key) { given.push_back(key); });
  EXPECT_EQ(given, (std::vector<int>{0, 63, 64, 255, 300}));
}
