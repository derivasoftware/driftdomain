#include <gtest/gtest.h>

#include "drift/dd/Scope.hpp"

using drift::dd::Scope;

/// A name declared in a module is written with its modules, outermost first; a scope knows the names further out.
TEST(TestScope, WritesANameWithTheModulesAroundIt) {
  const Scope root("d", {});
  const Scope inner = root.within("structure").within("members");
  EXPECT_TRUE(inner.inDomain());
  EXPECT_EQ(inner.domain(), "d");
  EXPECT_EQ(inner.canonical("operation"), "structure.members.operation");
  EXPECT_EQ(inner.at(1, "class"), "structure.class");
  EXPECT_EQ(inner.at(0, "class"), "class");
  EXPECT_EQ(root.canonical("element"), "element");
  EXPECT_FALSE(Scope().inDomain());
}
