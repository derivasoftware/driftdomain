// An instance written more than once, read as one (DS-955): what adds up, what is kept, what is said.
#include <gtest/gtest.h>

#include "drift/dd/store/Reopenings.hpp"

using drift::dd::store::MergeSpec;
using drift::dd::store::Ojson;
using drift::dd::store::Reopenings;

TEST(TestReopenings, ReadsNothingAgainWhenEachInstanceIsWrittenOnce) {
  Reopenings::Conflicts conflicts;
  const Ojson doc = Ojson::parse(R"({"instances": [{"kind": "t:a", "name": "x"}, {"kind": "t:b", "name": "x"}]})");
  EXPECT_FALSE(Reopenings::merged(doc, {}, conflicts));  // the same name under another kind: another instance
  EXPECT_TRUE(conflicts.empty());
}

TEST(TestReopenings, AddsALaterWritingToTheFirstWhereTheFirstStands) {
  Reopenings::Conflicts conflicts;
  const Ojson doc = Ojson::parse(R"({"instances": [
    {"kind": "t:m", "name": "x", "attributes": {"lang": "cpp", "tags": ["a"], "n": 1}, "refs": {"has": ["t:p"]}},
    {"kind": "t:m", "name": "y"},
    {"kind": "t:m", "name": "x", "attributes": {"lang": "python", "tags": ["b", "a"], "n": 2, "note": "new"},
     "refs": {"has": ["t:q", "t:p"], "uses": ["t:r"]}, "location": {"file": "f.ds", "line": 7}},
    {"kind": "t:m", "name": "x", "attributes": {"lang": "cpp", "n": 1}}]})");
  const Reopenings::Specs specs{{"t:m", MergeSpec{{"lang", "note"}, {"tags"}}}};
  const auto merged = Reopenings::merged(doc, specs, conflicts);
  ASSERT_TRUE(merged);
  const Ojson& all = (*merged)["instances"];
  ASSERT_EQ(all.size(), 2u);
  const Ojson& x = all[0];
  EXPECT_EQ(x["attributes"]["lang"], "cpp, python");  // joined, and cpp not again
  EXPECT_EQ(x["attributes"]["tags"], Ojson::parse(R"(["a", "b"])"));
  EXPECT_EQ(x["attributes"]["note"], "new");
  EXPECT_EQ(x["attributes"]["n"], 1);  // the first kept
  EXPECT_EQ(x["refs"]["has"], Ojson::parse(R"(["t:p", "t:q"])"));
  EXPECT_EQ(x["refs"]["uses"], Ojson::parse(R"(["t:r"])"));
  EXPECT_EQ(x["location"]["line"], 7);  // the first wrote none
  ASSERT_EQ(conflicts.size(), 1u);  // n written 2, then 1 again: said once, the first writing placed nowhere
  EXPECT_EQ(conflicts[0].id, 0);
  EXPECT_EQ(conflicts[0].attribute, "n");
  EXPECT_EQ(conflicts[0].message, "x writes n as 1 and as 2 (f.ds:7)");
}

TEST(TestReopenings, JoinsATextAsDsAddsAFieldUp) {
  EXPECT_EQ(Reopenings::joined("", "cpp"), "cpp");
  EXPECT_EQ(Reopenings::joined("cpp", "cpp"), "cpp");
  EXPECT_EQ(Reopenings::joined("cpp, python", "python"), "cpp, python");
  EXPECT_EQ(Reopenings::joined("cpp", "c"), "cpp, c");  // a part, not a prefix
}

// DS-1048: where each ref writes each target adds up; a target located twice keeps where it was first written
TEST(TestReopenings, KeepsWhereARefFirstWritesEachTarget) {
  Reopenings::Conflicts conflicts;
  const Ojson doc = Ojson::parse(R"({"instances": [
    {"kind": "t:m", "name": "x", "refs": {"has": ["t:p"]}, "ref_locations": {"has": {"t:p": {"file": "f", "line": 1}}}},
    {"kind": "t:m", "name": "x", "refs": {"has": ["t:p", "t:q"]},
     "ref_locations": {"has": {"t:p": {"file": "f", "line": 5}, "t:q": {"file": "f", "line": 6}}}}]})");
  const auto merged = Reopenings::merged(doc, {}, conflicts);
  ASSERT_TRUE(merged);
  EXPECT_EQ((*merged)["instances"][0]["ref_locations"],
            Ojson::parse(R"({"has": {"t:p": {"file": "f", "line": 1}, "t:q": {"file": "f", "line": 6}}})"));
}
