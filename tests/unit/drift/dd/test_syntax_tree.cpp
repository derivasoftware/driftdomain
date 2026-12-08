#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/SyntaxTree.hpp"

using drift::dd::SyntaxTree;

/// A string keeps every backslash but those of \" and \; a number with a point is a float; a key loses its colon.
TEST(TestSyntaxTree, ReadsTheValuesWrittenAsThePocsReaderDoes) {
  ParsedDd parsed;
  const SyntaxTree tree = parsed.tree(
      "domain d {\n  entity e \"a \\\"b\\\" \\\\d+\" \"c\" {\n    attribute n: number = 1.5\n    attribute k: int = 3\n  }\n  words {\n    "
      "e: \"w\"\n  }\n}\n");
  const TSNode entity = ParsedDd::first(tree.root(), "entity");
  EXPECT_EQ(tree.meaning(SyntaxTree::field(entity, "meaning")), "a \"b\" \\d+c");
  const std::vector<TSNode> attributes = SyntaxTree::named(entity, {"attribute"});
  ASSERT_EQ(attributes.size(), 2u);
  EXPECT_TRUE(tree.literal(SyntaxTree::field(attributes[0], "default")).is_number_float());
  EXPECT_EQ(tree.literal(SyntaxTree::field(attributes[1], "default")), 3);
  EXPECT_EQ(tree.key(SyntaxTree::field(ParsedDd::first(tree.root(), "word_entry"), "key")), "e");
  EXPECT_EQ(tree.place(entity), "t.dd:2:3");
}

/// A tree with an error is placed at its first error node, which a reader reports as its syntax error.
TEST(TestSyntaxTree, FindsWhereATreeStopsParsing) {
  ParsedDd parsed;
  const SyntaxTree tree = parsed.tree("domain d {\n  entity {\n}\n");
  ASSERT_TRUE(ts_node_has_error(tree.root()));
  EXPECT_EQ(tree.place(SyntaxTree::firstError(tree.root())), "t.dd:2:3");
  EXPECT_TRUE(SyntaxTree::kids(tree.root()).size() >= 1u);
}
