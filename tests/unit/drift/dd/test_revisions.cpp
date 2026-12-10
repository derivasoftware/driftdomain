// Revisions (DS-961): what a pinned name is, a revision's number, and the highest revision loaded per base.
#include <gtest/gtest.h>

#include <string>

#include "LoadedDomain.hpp"
#include "drift/dd/Revisions.hpp"

using namespace drift::dd;

namespace {
/// d's req (names REQ-n-r, their revision -r) and a sub kind under it, with REQ-1 loaded at 1, 3 and 2.
std::string domain() {
  return R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
    {"name": "req", "parent": "static", "name_pattern": "^REQ-\\d+-\\d+$", "revision": "-\\d+$"},
    {"name": "sub", "parent": "req"},
    {"name": "plain", "parent": "static"}]}]})";
}
std::string instances() {
  return R"({"ir": "dd-ir/0", "instances": [
    {"kind": "d:req", "name": "REQ-1-1"}, {"kind": "d:sub", "name": "REQ-1-3"}, {"kind": "d:req", "name": "REQ-1-2"},
    {"kind": "d:req", "name": "REQ-2-1"}, {"kind": "d:plain", "name": "P"}]})";
}
}  // namespace

TEST(TestRevisions, SaysWhichKindsNamesCarryARevisionDescendantsIncluded) {
  LoadedDomain loaded(domain(), instances());
  const Revisions revisions(loaded.model, loaded.workspace);
  EXPECT_TRUE(revisions.any());
  EXPECT_TRUE(revisions.carried(loaded.model.kindId("d:req")));
  EXPECT_TRUE(revisions.carried(loaded.model.kindId("d:sub")));
  EXPECT_FALSE(revisions.carried(loaded.model.kindId("d:plain")));
  EXPECT_FALSE(revisions.carried(-1));
}

TEST(TestRevisions, FindsARevisionOnlyInANameOfItsKindsShape) {
  LoadedDomain loaded(domain(), instances());
  const Revisions revisions(loaded.model, loaded.workspace);
  const int req = loaded.model.kindId("d:req");
  EXPECT_EQ(revisions.pinned(req, "REQ-7-4"), 5u);
  EXPECT_EQ(revisions.pinned(req, "d:REQ-7-4"), 7u);  // qualified: its place in what was written
  EXPECT_EQ(revisions.pinned(req, "REQ-7"), std::string::npos);  // "-7" would split it, but it is not a pinned name
  EXPECT_EQ(revisions.pinned(loaded.model.kindId("d:plain"), "REQ-7-4"), std::string::npos);
}

TEST(TestRevisions, KeepsTheHighestRevisionLoadedOfEachBase) {
  LoadedDomain loaded(domain(), instances());
  const Revisions revisions(loaded.model, loaded.workspace);
  EXPECT_EQ(revisions.latest("d:REQ-1"), loaded.id("REQ-1-3"));  // a sub's revision counts as its parent's
  EXPECT_EQ(revisions.latest("d:REQ-2"), loaded.id("REQ-2-1"));
  EXPECT_EQ(revisions.latest("d:REQ-9"), -1);
}

TEST(TestRevisions, ReadsARevisionsNumberFromItsLastDigits) {
  EXPECT_EQ(Revisions::number("-12"), 12);
  EXPECT_EQ(Revisions::number("rev3b"), 3);
  EXPECT_EQ(Revisions::number("-"), 0);
}

TEST(TestRevisions, AsksNothingMoreWhenNoKindCarriesARevision) {
  LoadedDomain loaded;
  EXPECT_FALSE(Revisions(loaded.model, loaded.workspace).any());
}

TEST(TestRevisions, SaysNoKindCarriesOneWhenNoneDeclaresIt) {  // nothing allocated, nothing read past it (DS-1044)
  LoadedDomain loaded(LoadedDomain::ir(), LoadedDomain::instances());
  const Revisions revisions(loaded.model, loaded.workspace);
  EXPECT_FALSE(revisions.any());
  EXPECT_FALSE(revisions.carried(loaded.model.kindId("d:req")));
  EXPECT_EQ(revisions.pinned(loaded.model.kindId("d:req"), "R1"), std::string::npos);
}
