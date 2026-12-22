#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/store/Revisions.hpp"

using drift::dd::store::Instance;
using drift::dd::store::Revisions;

static Instance named(int kind, const std::string& name) {
  Instance i;
  i.kind = kind;
  i.domain = "spec";
  i.name = name;
  return i;
}

TEST(TestRevisions, APinnedNameHasItsKindsShapeAndTheRevisionSplitsIt) {
  Revisions r;
  r.carry(0, "^(REQ|THEME)-\\d{5}-\\d+$", "-\\d+$");
  EXPECT_TRUE(r.carried(0));
  EXPECT_FALSE(r.carried(1));
  EXPECT_EQ(r.pinned(0, "REQ-00009-3"), 9u);
  EXPECT_EQ(r.pinned(0, "spec:REQ-00009-3"), 14u);
  EXPECT_EQ(r.pinned(0, "REQ-00009"), std::string::npos);  // not of the shape
  EXPECT_EQ(r.pinned(1, "REQ-00009-3"), std::string::npos);
}

TEST(TestRevisions, TheLatestOfABaseIsItsHighestRevisionLoadedQualifiedOrInTheRefsDomains) {
  Revisions r;
  r.carry(0, "^(REQ|THEME)-\\d{5}-\\d+$", "-\\d+$");
  r.index({named(0, "REQ-00009-1"), named(0, "REQ-00009-3"), named(0, "REQ-00009-2"), named(1, "REQ-00010-1")});
  EXPECT_EQ(r.latest("REQ-00009", {"other", "spec"}), 1);
  EXPECT_EQ(r.latest("spec:REQ-00009", {}), 1);
  EXPECT_EQ(r.latest("REQ-00010", {"spec"}), -1);  // of a kind whose names carry none
  EXPECT_EQ(Revisions::number("-12"), 12);
  EXPECT_EQ(Revisions::number("-a"), 0);
}

TEST(TestRevisions, OneInstanceMoreSaysWhetherItIsTheFirstOfItsBaseAndIndexingAgainForgetsTheRest) {
  // DS-1363: the first of a base makes no name written before read otherwise
  Revisions r;
  r.carry(0, "^(REQ|THEME)-\\d{5}-\\d+$", "-\\d+$");
  EXPECT_TRUE(r.add(named(0, "REQ-00009-2"), 4));
  EXPECT_FALSE(r.add(named(0, "REQ-00009-3"), 5));
  EXPECT_FALSE(r.add(named(0, "REQ-00009-1"), 6));
  EXPECT_TRUE(r.add(named(1, "loose"), 7));
  EXPECT_EQ(r.latest("spec:REQ-00009", {}), 5);
  r.index({named(0, "REQ-00010-1")});
  EXPECT_EQ(r.latest("spec:REQ-00009", {}), -1);
}
