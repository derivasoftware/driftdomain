#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/Skip.hpp"
#include "drift/dd/store/Values.hpp"

using drift::dd::store::Skip;
using drift::dd::store::Values;

TEST(TestValues, ABaseIsTheTextBeforeANumberedTail) {
  EXPECT_EQ(Values::baseOf("REQ-00001-2"), "REQ-00001");
  EXPECT_EQ(Values::baseOf("name-x"), "name-x");
  EXPECT_EQ(Values::baseOf("trailing-"), "trailing-");
}

TEST(TestValues, ARevisionIsTheNumberedTailAndAbsentWithoutOne) {
  EXPECT_EQ(Values::revisionOf("REQ-00001-12"), 12);
  EXPECT_THROW(Values::revisionOf("plain"), Skip);
}

TEST(TestValues, TwoCollectionsIntersectWhenTheyShareAMember) {
  EXPECT_TRUE(Values::intersects(std::vector<int>{1, 2}, std::vector<int>{2, 3}));
  EXPECT_FALSE(Values::intersects(std::vector<int>{1}, std::vector<int>{3}));
  EXPECT_TRUE(Values::intersects(std::vector<std::string>{"a"}, std::set<std::string>{"a"}));
  EXPECT_TRUE(Values::intersects(std::vector<std::int64_t>{2}, std::vector<double>{2.0}));  // by their JSON
}

TEST(TestValues, ChangedKeysAreTheKeysThatDifferSortedAndNotExcepted) {
  const std::map<std::string, std::string> a{{"x", "1"}, {"y", "2"}, {"z", "3"}};
  const std::map<std::string, std::string> b{{"x", "1"}, {"y", "9"}, {"w", "0"}};
  EXPECT_EQ(Values::changedKeys(a, b, {"z"}), (std::vector<std::string>{"w", "y"}));
}

TEST(TestValues, AMessageFillsEachKeyAndJoinsAList) {
  EXPECT_EQ(Values::joined({"a", "b"}), "a, b");
  EXPECT_EQ(Values::fill("{a} and {b} {", [](const std::string& k) { return "<" + k + ">"; }), "<a> and <b> {");
}

TEST(TestValues, AStemDropsATrailingVersionAndKeepsOneCharacter) {
  EXPECT_EQ(Values::stem("python3"), "python");
  EXPECT_EQ(Values::stem("cpp17"), "cpp");
  EXPECT_EQ(Values::stem("go"), "go");
  EXPECT_EQ(Values::stem("9"), "9");
}

TEST(TestValues, TwoNamesAreOneEditApartByOneInsertionDeletionSubstitutionOrSwap) {
  EXPECT_TRUE(Values::oneEditApart("cobl", "cobol"));     // an insertion
  EXPECT_TRUE(Values::oneEditApart("pythonn", "python"));  // a deletion
  EXPECT_TRUE(Values::oneEditApart("kobol", "cobol"));    // a substitution
  EXPECT_TRUE(Values::oneEditApart("pyhton", "python"));  // two neighbours swapped
  EXPECT_FALSE(Values::oneEditApart("cobol", "cobol"));   // the same name is no misspelling
  EXPECT_FALSE(Values::oneEditApart("rust", "ruby"));     // two edits
  EXPECT_FALSE(Values::oneEditApart("c", "cpp"));         // two insertions
}

TEST(TestValues, AJoinPutsTheSeparatorBetweenEachTwoMembersEvenEmptyOnes) {
  EXPECT_EQ(Values::join({"a", "b", "c"}, " | "), "a | b | c");
  EXPECT_EQ(Values::join({"", "b"}, ","), ",b");
  EXPECT_EQ(Values::join({}, ","), "");
}

TEST(TestValues, TwoListsAreTheSameWhenTheyHoldTheSameValuesInAnyOrderEachOnce) {
  using drift::dd::store::Values;
  EXPECT_TRUE(Values::same(std::vector<std::string>{"b", "a", "a"}, std::vector<std::string>{"a", "b"}));
  EXPECT_FALSE(Values::same(std::vector<std::string>{"a"}, std::vector<std::string>{"a", "c"}));
  EXPECT_TRUE(Values::same(std::vector<std::string>{}, std::vector<std::string>{}));
}

TEST(TestValues, ASplitTrimsEachPartAndDropsTheEmptyOnes) {
  EXPECT_EQ(Values::split(" cpp, python ,,  ", ","), (std::vector<std::string>{"cpp", "python"}));
  EXPECT_EQ(Values::split("go", ","), (std::vector<std::string>{"go"}));
  EXPECT_TRUE(Values::split(" ", ",").empty());
}

TEST(TestValues, UniqueKeepsEachMemberOnceSorted) {
  EXPECT_EQ(Values::unique(std::vector<std::string>{"python", "cpp", "python"}), (std::vector<std::string>{"cpp", "python"}));
}

TEST(TestValues, TheFirstAndTheRestOfAListAndAnEmptyOneReadsAsAbsent) {
  const std::vector<std::string> xs{"a", "b", "c"};
  EXPECT_EQ(Values::first(xs), "a");
  EXPECT_EQ(Values::rest(xs), (std::vector<std::string>{"b", "c"}));
  EXPECT_THROW(Values::first(std::vector<std::string>{}), drift::dd::store::Skip);
  EXPECT_THROW(Values::rest(std::vector<std::string>{}), drift::dd::store::Skip);
}
