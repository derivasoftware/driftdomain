#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/Expressions.hpp"
#include "drift/dd/Names.hpp"

using drift::dd::Expressions;
using drift::dd::Json;
using drift::dd::Names;
using drift::dd::Scope;
using drift::dd::SyntaxTree;

/// A bare enum value is an enum unless a name in sight is called so; `matches` is a call; a member is a path; a
/// quantifier's where sees its variable.
TEST(TestExpressions, WritesAnExpressionAsDdIrDoes) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  enum status { draft, approved }\n  entity r {\n    attribute status: status\n    ref by -> r [0..*]\n  }\n"
        "  check C : error {\n    for r x\n    where x.status == approved and x.name matches \"R-.*\"\n"
        "    always any(y in x.by where y.status == draft)\n  }\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {});
  const Expressions exprs(trees[0], names, scope, {"x"});
  const TSNode check = ParsedDd::first(trees[0].root(), "check");
  const Json where = exprs.of(SyntaxTree::field(check, "where"));
  EXPECT_EQ(
      where.dump(),
      R"({"op":"and","l":{"op":"==","l":{"path":["x","status"]},"r":{"enum":"approved"}},"r":{"call":"matches","args":[{"path":["x","name"]},{"lit":"R-.*"}]}})");
  const Json any = exprs.of(SyntaxTree::field(check, "condition"));
  EXPECT_EQ(any.dump(),
            R"({"quant":"any","in":{"path":["x","by"]},"var":"y","where":{"op":"==","l":{"path":["y","status"]},"r":{"enum":"draft"}}})");
}
