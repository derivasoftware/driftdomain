#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/Expressions.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Names.hpp"

using drift::dd::Expressions;
using drift::dd::Json;
using drift::dd::Names;
using drift::dd::Scope;
using drift::dd::SyntaxTree;

namespace {

/// The expression of the file's predicate at `index`, in the order written.
TSNode written(const SyntaxTree& tree, std::size_t index) {
  std::vector<TSNode> found;
  SyntaxTree::walk(tree.root(), [&](TSNode node) {
    if (SyntaxTree::type(node) == "predicate") found.push_back(node);
  });
  return SyntaxTree::field(found.at(index), "expression");
}

}  // namespace

/// A bare enum value is an enum unless a name in sight is called so; `matches` is a call; a member is a path; a
/// quantifier's where sees its variable.
TEST(TestExpressions, WritesAnExpressionAsDdIrDoes) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  enum status { draft, approved }\n  entity r {\n    attribute status: status\n    ref by -> r [0..*]\n  }\n"
        "  predicate one(r x): x.status == approved and x.name matches \"R-.*\"\n"
        "  predicate two(r x): any(y in x.by where y.status == draft)\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {});
  const Expressions exprs(trees[0], names, scope, {"x"});
  const Json where = exprs.of(written(trees[0], 0));
  EXPECT_EQ(
      where.dump(),
      R"({"op":"and","l":{"op":"==","l":{"path":["x","status"]},"r":{"enum":"approved"}},"r":{"call":"matches","args":[{"path":["x","name"]},{"lit":"R-.*"}]}})");
  const Json any = exprs.of(written(trees[0], 1));
  EXPECT_EQ(any.dump(),
            R"({"quant":"any","in":{"path":["x","by"]},"var":"y","where":{"op":"==","l":{"path":["y","status"]},"r":{"enum":"draft"}}})");
}

/// `first` with a variable is the quantifier; first(x) stays the call it always was (DS-973).
TEST(TestExpressions, WritesFirstAsAQuantifierWithAVariableAndAsACallWithout) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  entity r {\n    attribute tags: list<text>\n  }\n"
        "  predicate one(r x): first(x.tags) == \"a\"\n"
        "  predicate two(r x): first(t in x.tags where t != \"b\") == \"a\"\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {});
  const Expressions exprs(trees[0], names, scope, {"x"});
  EXPECT_EQ(exprs.of(written(trees[0], 0)).dump(),
            R"({"op":"==","l":{"call":"first","args":[{"path":["x","tags"]}]},"r":{"lit":"a"}})");
  EXPECT_EQ(exprs.of(written(trees[0], 1)).dump(),
            R"({"op":"==","l":{"quant":"first","in":{"path":["x","tags"]},"var":"t","where":{"op":"!=","l":{"path":["t"]},"r":{"lit":"b"}}},"r":{"lit":"a"}})");
}

/// members(e) names its enum as an attribute's type does: from the module the expression is in (DS-973).
TEST(TestExpressions, NamesAnEnumInMembersFromTheModuleItIsIn) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  module m {\n    enum language { go, cpp }\n    entity r {\n      attribute l: text\n    }\n"
        "    predicate one(r x): x.l in members(language)\n  }\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {"m"});
  const Expressions exprs(trees[0], names, scope, {"x"});
  EXPECT_EQ(exprs.of(written(trees[0], 0)).dump(),
            R"({"op":"in","l":{"path":["x","l"]},"r":{"call":"members","args":[{"path":["m.language"]}]}})");
}

/// `count` with a variable is the quantifier; count(x) stays the call it always was (DS-1052).
TEST(TestExpressions, WritesCountAsAQuantifierWithAVariableAndAsACallWithout) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  entity r {\n    attribute tags: list<text>\n  }\n"
        "  predicate one(r x): count(x.tags) > 1\n"
        "  predicate two(r x): count(t in x.tags where t != \"b\") == 1\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {});
  const Expressions exprs(trees[0], names, scope, {"x"});
  EXPECT_EQ(exprs.of(written(trees[0], 0)).dump(),
            R"({"op":">","l":{"call":"count","args":[{"path":["x","tags"]}]},"r":{"lit":1}})");
  EXPECT_EQ(exprs.of(written(trees[0], 1)).dump(),
            R"({"op":"==","l":{"quant":"count","in":{"path":["x","tags"]},"var":"t","where":{"op":"!=","l":{"path":["t"]},"r":{"lit":"b"}}},"r":{"lit":1}})");
}

/// A list holds texts, numbers and the values of an enum, bare as anywhere else (DS-1379); another bare name is refused.
TEST(TestExpressions, WritesAnEnumsValueInAListByItsTextAndRefusesAnotherBareName) {
  ParsedDd parsed;
  const std::vector<SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  enum status { draft, approved }\n  entity r {\n    attribute status: status\n  }\n"
        "  predicate one(r x): x.status in [draft, \"approved\"]\n  predicate two(r x): x.status in [drat]\n}\n"}});
  const Names names(trees);
  const Scope scope("d", {});
  const Expressions exprs(trees[0], names, scope, {"x"}, false);
  EXPECT_EQ(exprs.of(written(trees[0], 0)).dump(), R"({"op":"in","l":{"path":["x","status"]},"r":{"lit":["draft","approved"]}})");
  try {
    exprs.of(written(trees[0], 1));
    FAIL() << "read";
  } catch (const drift::dd::ReadError& error) {
    EXPECT_STREQ(error.what(), "a.dd:7:36: 'drat' in a list is no value of an enum of the domain; a text goes in quotes");
  }
}
