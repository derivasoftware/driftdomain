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

/// `first` with a variable is the quantifier; first(x) stays the call it always was (DS-973).
TEST(TestExpressions, WritesFirstAsAQuantifierWithAVariableAndAsACallWithout) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  entity r {\n    attribute tags: list<text>\n  }\n"
        "  check C : error {\n    for r x\n    where first(x.tags) == \"a\"\n"
        "    always first(t in x.tags where t != \"b\") == \"a\"\n  }\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {});
  const Expressions exprs(trees[0], names, scope, {"x"});
  const TSNode check = ParsedDd::first(trees[0].root(), "check");
  EXPECT_EQ(exprs.of(SyntaxTree::field(check, "where")).dump(),
            R"({"op":"==","l":{"call":"first","args":[{"path":["x","tags"]}]},"r":{"lit":"a"}})");
  EXPECT_EQ(exprs.of(SyntaxTree::field(check, "condition")).dump(),
            R"({"op":"==","l":{"quant":"first","in":{"path":["x","tags"]},"var":"t","where":{"op":"!=","l":{"path":["t"]},"r":{"lit":"b"}}},"r":{"lit":"a"}})");
}

/// members(e) names its enum as an attribute's type does: from the module the expression is in (DS-973).
TEST(TestExpressions, NamesAnEnumInMembersFromTheModuleItIsIn) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  module m {\n    enum language { go, cpp }\n    entity r {\n      attribute l: text\n    }\n"
        "    check C : error {\n      for r x\n      where x.l in members(language)\n    }\n  }\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {"m"});
  const Expressions exprs(trees[0], names, scope, {"x"});
  const TSNode check = ParsedDd::first(trees[0].root(), "check");
  EXPECT_EQ(exprs.of(SyntaxTree::field(check, "where")).dump(),
            R"({"op":"in","l":{"path":["x","l"]},"r":{"call":"members","args":[{"path":["m.language"]}]}})");
}

/// `count` with a variable is the quantifier; count(x) stays the call it always was (DS-1052).
TEST(TestExpressions, WritesCountAsAQuantifierWithAVariableAndAsACallWithout) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  entity r {\n    attribute tags: list<text>\n  }\n"
        "  check C : error {\n    for r x\n    where count(x.tags) > 1\n"
        "    always count(t in x.tags where t != \"b\") == 1\n  }\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {});
  const Expressions exprs(trees[0], names, scope, {"x"});
  const TSNode check = ParsedDd::first(trees[0].root(), "check");
  EXPECT_EQ(exprs.of(SyntaxTree::field(check, "where")).dump(),
            R"({"op":">","l":{"call":"count","args":[{"path":["x","tags"]}]},"r":{"lit":1}})");
  EXPECT_EQ(exprs.of(SyntaxTree::field(check, "condition")).dump(),
            R"({"op":"==","l":{"quant":"count","in":{"path":["x","tags"]},"var":"t","where":{"op":"!=","l":{"path":["t"]},"r":{"lit":"b"}}},"r":{"lit":1}})");
}
