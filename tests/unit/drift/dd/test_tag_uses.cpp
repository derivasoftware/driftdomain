#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/TagUses.hpp"

using drift::dd::TagUses;

/// A domain is one over its files: a group declared in the last file is used in the first, from any module.
TEST(TestTagUses, TakesAGroupDeclaredInAnyFileOfTheDomain) {
  ParsedDd parsed;
  EXPECT_TRUE(TagUses::refused(parsed.trees({{"a.dd", "domain d {\n  module m {\n    entity e {\n      tags t\n    }\n  }\n}\n"},
                                             {"b.dd", "domain d {\n  module n {\n    tag t \"x\"\n  }\n}\n"}}))
                  .empty());
}

/// Every refusal is said at once, each in its file.
TEST(TestTagUses, SaysEveryRefusalInTheOrderRead) {
  ParsedDd parsed;
  const auto refused = TagUses::refused(parsed.trees({{"a.dd", "domain d {\n  tag layer \"x\"\n  entity e {\n    tags no, layer, layer\n  }\n}\n"},
                                                      {"b.dd", "domain d {\n  entity f {\n    tags nor\n  }\n}\n"}}));
  ASSERT_EQ(refused.size(), 4u);
  EXPECT_EQ(refused[0].rfind("a.dd:2:7: tag layer", 0), 0u) << refused[0];
  EXPECT_EQ(refused[1].rfind("a.dd:4:10: tags of e: no tag no ", 0), 0u) << refused[1];
  EXPECT_EQ(refused[2].rfind("a.dd:4:21: tags of e: layer is written twice", 0), 0u) << refused[2];
  EXPECT_EQ(refused[3].rfind("b.dd:3:10: tags of f: no tag nor ", 0), 0u) << refused[3];
}
