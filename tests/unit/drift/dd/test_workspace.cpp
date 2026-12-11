#include <gtest/gtest.h>

#include "LoadedDomain.hpp"

TEST(TestWorkspace, NavigatesARefAndItsInverse) {
  LoadedDomain loaded;
  EXPECT_EQ(loaded.workspace.navigate(loaded.id("R1"), "parent"), (std::vector<int>{loaded.id("R2")}));
  EXPECT_EQ(loaded.workspace.navigate(loaded.id("R2"), "children"), (std::vector<int>{loaded.id("R1"), loaded.id("R3")}));
  EXPECT_TRUE(loaded.workspace.navigate(loaded.id("R2"), "parent").empty());
}

TEST(TestWorkspace, NamesAnInstanceBareInItsOwnDomain) {
  LoadedDomain loaded;
  EXPECT_EQ(loaded.workspace.display(loaded.id("R1"), 0), "R1");
  EXPECT_EQ(loaded.workspace.display(loaded.id("R1"), 1), "d:R1");
  EXPECT_EQ(loaded.workspace.idOf("d:none"), -1);
}

/// Instances of different kinds may share a name (DS-957): the name finds them all, in the order added, and idOf the first.
TEST(TestWorkspace, ANameSharedByInstancesOfTwoKindsFindsThemAllInTheOrderAdded) {
  LoadedDomain loaded;
  drift::dd::Instance spec, package;
  spec.qualified = package.qualified = "d:shared";
  spec.kindText = "d:spec";
  package.kindText = "d:package";
  const int first = loaded.workspace.add(spec), second = loaded.workspace.add(package);
  EXPECT_EQ(loaded.workspace.idsOf("d:shared"), (std::vector<int>{first, second}));
  EXPECT_EQ(loaded.workspace.idOf("d:shared"), first);
  EXPECT_TRUE(loaded.workspace.idsOf("d:none").empty());
}

TEST(TestWorkspace, ResetClearsTheValuesAndTheRelations) {
  LoadedDomain loaded;
  loaded.workspace.reset();
  EXPECT_TRUE(loaded.workspace.instance(loaded.id("R1")).values.empty());
  EXPECT_TRUE(loaded.workspace.navigate(loaded.id("R1"), "parent").empty());
}

/// DS-958: written gives a ref's targets in the order they were written, each once, as ds's Resolver climbs a type's
/// bases; navigate gives them sorted. A ref the kind does not declare, an inverse, is navigate's.
TEST(TestWorkspace, WrittenKeepsTheOrderARefsTargetsWereWrittenInEachOnce) {
  const std::string written = R"({"ir": "dd-ir/0", "instances": [
      {"kind": "d:req", "name": "R1", "attributes": {"status": "draft"}, "refs": {"parent": ["R3", "R2", "R3"]}},
      {"kind": "d:req", "name": "R2", "attributes": {"status": "draft"}},
      {"kind": "d:req", "name": "R3", "attributes": {"status": "draft"}}]})";
  LoadedDomain loaded(LoadedDomain::ir(), written);
  EXPECT_EQ(loaded.workspace.written(loaded.id("R1"), "parent"), (std::vector<int>{loaded.id("R3"), loaded.id("R2")}));
  EXPECT_EQ(loaded.workspace.navigate(loaded.id("R1"), "parent"), (std::vector<int>{loaded.id("R2"), loaded.id("R3")}));
  EXPECT_EQ(loaded.workspace.written(loaded.id("R2"), "children"), (std::vector<int>{loaded.id("R1")}));
  EXPECT_TRUE(loaded.workspace.written(loaded.id("R2"), "parent").empty());
}
