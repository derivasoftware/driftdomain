// Group and cycle bindings over a workspace (DS-598).
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/Cycles.hpp"
#include "drift/dd/Groups.hpp"

using namespace drift::dd;

TEST(TestGroups, GroupsAKindsInstancesByAKeyInTheOrderTheyCome) {
  LoadedDomain loaded;
  const std::vector<Value> groups =
      Groups(loaded.workspace, loaded.inProgress).of(Json::parse(R"({"_kind": 0, "member": "r", "by": {"path": ["r", "status"]}})"));
  ASSERT_EQ(groups.size(), 2u);
  EXPECT_EQ(groups[0].raw, Json::array({"R1"}));
  EXPECT_EQ(groups[1].raw, Json::array({"R2", "R3"}));
  EXPECT_EQ(groups[1].entity, loaded.id("R2"));
}

TEST(TestGroups, LeavesOutAMemberWhoseKeyIsAbsent) {
  LoadedDomain loaded;
  const std::vector<Value> groups =
      Groups(loaded.workspace, loaded.inProgress).of(Json::parse(R"({"_kind": 0, "member": "r", "by": {"path": ["r", "n"]}})"));
  ASSERT_EQ(groups.size(), 1u);
  EXPECT_EQ(groups[0].seq, (std::vector<int>{loaded.id("R1")}));
}

TEST(TestCycles, FindsEachCycleOnceClosedWhereTheWalkEnteredIt) {
  std::string ir = LoadedDomain::ir();
  ir.replace(ir.find(R"("max": 1)"), 8, R"("max": null)");
  LoadedDomain loaded(ir, R"({"ir": "dd-ir/0", "instances": [
    {"kind": "d:req", "name": "RA", "attributes": {"status": "draft"}, "refs": {"parent": ["RB", "RA"]}},
    {"kind": "d:req", "name": "RB", "attributes": {"status": "draft"}, "refs": {"parent": ["RA"]}},
    {"kind": "d:req", "name": "RC", "attributes": {"status": "draft"}, "refs": {"parent": ["RA"]}}]})");
  const std::vector<Value> cycles = Cycles(loaded.workspace).of(Json::parse(R"({"_kind": 0, "ref": "parent"})"));
  ASSERT_EQ(cycles.size(), 1u);
  EXPECT_EQ(cycles[0].raw, Json::array({"RA", "RB", "RA"}));
  EXPECT_EQ(cycles[0].entity, loaded.id("RA"));
}
