#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/Names.hpp"

using drift::dd::Names;
using drift::dd::Scope;

/// A name is searched in its module, then outwards; another domain's name and a name nothing declares are kept; an
/// enum's family is none of its values.
TEST(TestNames, ResolvesANameFromItsModuleOutwards) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd",
                     "domain d {\n  entity element {\n    attribute name: text\n  }\n  module structure {\n    enum visibility : kind { "
                     "public, private }\n"
                     "    entity class : element {\n      ref base -> class [0..1]\n    }\n  }\n}\n"}});
  const Names names(trees);
  const Scope structure = Scope("d", {}).within("structure");
  EXPECT_EQ(names.resolve("class", "entity", structure), "structure.class");
  EXPECT_EQ(names.resolve("element", "entity", structure), "element");
  EXPECT_EQ(names.resolve("class", "entity", Scope("d", {})), "class");
  EXPECT_EQ(names.resolve("other:class", "entity", structure), "other:class");
  EXPECT_EQ(names.resolve("class", "entity", Scope()), "class");
  EXPECT_EQ(names.resolve("visibility", "enum", structure), "structure.visibility");
  EXPECT_EQ(names.enumValues(), (std::set<std::string>{"public", "private"}));
  EXPECT_EQ(names.enumNames(), (std::set<std::string>{"visibility"}));
  EXPECT_TRUE(names.paths().count("base") && names.paths().count("name"));
  EXPECT_EQ(names.refsOf("d"), (std::set<std::string>{"base"}));
  EXPECT_TRUE(names.refsOf("none").empty());
}

/// A name written by its full path resolves to itself, and is still declared; one nothing declares, or declares as
/// another kind, is not (DS-1159).
TEST(TestNames, DeclaresANameWrittenByItsFullPath) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd", "domain d {\n  module catalogue {\n    module enums {\n      enum mark { red, blue }\n    }\n  }\n}\n"},
                    {"b.dd", "domain d {\n  module shop {\n    entity item {\n    }\n  }\n}\n"}});
  const Names names(trees);
  const Scope shop = Scope("d", {}).within("shop");
  EXPECT_EQ(names.resolve("catalogue.enums.mark", "enum", shop), "catalogue.enums.mark");
  EXPECT_TRUE(names.declares("catalogue.enums.mark", "enum", shop));
  EXPECT_FALSE(names.declares("catalogue.enums.mark", "entity", shop));
  EXPECT_FALSE(names.declares("catalogue.mark", "enum", shop));
  EXPECT_TRUE(names.declares("item", "entity", shop));
  EXPECT_FALSE(names.declares("other:catalogue.enums.mark", "enum", shop));
}
