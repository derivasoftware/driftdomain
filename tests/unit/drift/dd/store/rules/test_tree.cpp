#include <gtest/gtest.h>

#include "drift/dd/store/rules/Parser.hpp"
#include "drift/dd/store/rules/Tree.hpp"

using drift::dd::store::rules::Parser;
using drift::dd::store::rules::Tree;

/// The named nodes tree-sitter writes for what was read, the anonymous ones (not, is, ::, *) left out.
TEST(TestTree, WritesTheNodesTreeSitterWrites) {
  EXPECT_EQ(Tree::of(Parser::ranges("class c in p@m")),
            "(rule_for (range (name) (name) (qualified_name (package_prefix) (name))))");
  EXPECT_EQ(Tree::of("rule_never", Parser::literals("not m in x::*, k(a), arg(k, p, \"v\"), true != id(x)")),
            "(rule_never (literal (in_atom (qualified_name (name)) (qualified_name (name)))) "
            "(literal (call_atom (qualified_name (name)) (qualified_name (name)))) "
            "(literal (arg_atom (qualified_name (name)) (name) (string))) "
            "(literal (compare_atom (boolean) (property_term (name)))))");
  EXPECT_EQ(Tree::of("definition_case", Parser::literals("x.f < 3, a r b, a is k")),
            "(definition_case (literal (compare_atom (field_term (name) (name)) (number))) "
            "(literal (relation_atom (qualified_name (name)) (name) (qualified_name (name)))) "
            "(literal (kind_atom (qualified_name (name)) (name))))");
}
