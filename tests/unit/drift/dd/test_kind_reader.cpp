#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/KindReader.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/ReadError.hpp"

using drift::dd::Json;
using drift::dd::KindReader;
using drift::dd::Names;
using drift::dd::Scope;

/// The PoC's conventions: no base is static's, a ref with no base is about, an unnamed rule is named after the call it
/// is or after its owner and place, and a rule with no severity is an error.
TEST(TestKindReader, ReadsAnEntityWithThePocsConventions) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd",
                     "domain d {\n  entity r {\n    attribute n: int = 1 {\n      rule n > 0\n    }\n    ref by -> r [0..*] {\n      rule "
                     "no-cycle(by)\n    }\n  }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const Json entity = kinds.entity(trees[0], ParsedDd::first(trees[0].root(), "entity"), Scope("d", {}));
  EXPECT_EQ(entity["parent"], "static");
  EXPECT_EQ(entity["attributes"][0]["rules"][0]["name"], "n-1");
  EXPECT_EQ(entity["attributes"][0]["rules"][0]["severity"], "error");
  EXPECT_EQ(entity["attributes"][0]["default"], 1);
  EXPECT_EQ(entity["refs"][0]["base"], "about");
  EXPECT_EQ(entity["refs"][0]["max"], nullptr);
  EXPECT_EQ(entity["refs"][0]["rules"][0]["name"], "no-cycle");
}

/// An enum's family is written apart from its values; a union target is a list; `*` is any kind.
TEST(TestKindReader, ReadsAnEnumsFamilyAndATargetsForms) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
      {{"a.dd",
        "domain d {\n  enum s : text { a, b }\n  entity e {\n    ref x -> e | f [1]\n    ref y -> * [1]\n  }\n  entity f {\n  }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  EXPECT_EQ(kinds.enumeration(trees[0], ParsedDd::first(trees[0].root(), "enum")).dump(),
            R"({"name":"s","values":["a","b"],"family":"text","location":{"file":"a.dd","line":2,"end_line":2}})");
  const Json entity = kinds.entity(trees[0], ParsedDd::first(trees[0].root(), "entity"), Scope("d", {}));
  EXPECT_EQ(entity["refs"][0]["target"].dump(), R"(["e","f"])");
  EXPECT_EQ(entity["refs"][1]["target"], "*");
}

/// `abstract` after the parent is written into the IR as "abstract": true (DS-974).
TEST(TestKindReader, WritesAnAbstractEntityAsAbstract) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd", "domain d {\n  entity box : static abstract { }\n  entity package : box { }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const Json box = kinds.entity(trees[0], ParsedDd::first(trees[0].root(), "entity"), Scope("d", {}));
  EXPECT_EQ(box.value("abstract", false), true);
  EXPECT_EQ(box["parent"], "static");
}

/// `syntax(<clause>)` writes the clause of the rule language the attribute's text is read as (DS-960); a bare `syntax`
/// writes none; a name that is no clause does not read.
TEST(TestKindReader, WritesTheProductionASyntaxAttributeIsReadAs) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
      {{"a.dd", "domain d {\n  entity r {\n    attribute for: text? syntax(for)\n    attribute o: text? syntax\n  }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const Json entity = kinds.entity(trees[0], ParsedDd::first(trees[0].root(), "entity"), Scope("d", {}));
  EXPECT_EQ(entity["attributes"][0]["source"], "syntax");
  EXPECT_EQ(entity["attributes"][0]["clause"], "for");
  EXPECT_FALSE(entity["attributes"][1].contains("clause"));
  ParsedDd bad;
  const std::vector<drift::dd::SyntaxTree> wrong =
      bad.trees({{"a.dd", "domain d {\n  entity r {\n    attribute for: text? syntax(sentences)\n  }\n}\n"}});
  const Names wrongNames(wrong);
  const KindReader wrongKinds(wrongNames);
  EXPECT_THROW(wrongKinds.entity(wrong[0], ParsedDd::first(wrong[0].root(), "entity"), Scope("d", {})), drift::dd::ReadError);
}

/// A contains ref marked ordered says so in the document; one not marked writes nothing of it (DS-1044).
TEST(TestKindReader, WritesAnOrderedContainsRefAsOrdered) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
      {{"a.dd", "domain d {\n  entity s : dynamic {\n    ref steps -> s [0..*] : contains ordered inverse holder\n"
                "    ref parts -> s [0..*] : contains\n  }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const Json entity = kinds.entity(trees[0], ParsedDd::first(trees[0].root(), "entity"), Scope("d", {}));
  EXPECT_EQ(entity["refs"][0]["ordered"], true);
  EXPECT_EQ(entity["refs"][0]["inverse"], "holder");
  EXPECT_FALSE(entity["refs"][1].contains("ordered"));
}

/// A ref marked derived says so in the document, after its base or with none; with none, the mark is not read as its
/// base (DS-1084).
TEST(TestKindReader, WritesARefMarkedDerivedAsDerivedWithOrWithoutABase) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
      {{"a.dd", "domain d {\n  entity s : dynamic {\n    ref owns -> s [0..*] : depends derived inverse owned-by\n"
                "    ref via -> s [0..*] derived\n    ref parts -> s [0..*] : contains\n  }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const Json entity = kinds.entity(trees[0], ParsedDd::first(trees[0].root(), "entity"), Scope("d", {}));
  EXPECT_EQ(entity["refs"][0]["derived"], true);
  EXPECT_EQ(entity["refs"][0]["base"], "depends");
  EXPECT_EQ(entity["refs"][0]["inverse"], "owned-by");
  EXPECT_EQ(entity["refs"][1]["derived"], true);
  EXPECT_EQ(entity["refs"][1]["base"], "about");  // no base written: the default, not the mark
  EXPECT_FALSE(entity["refs"][2].contains("derived"));
}

/// An attribute typed by an enum's full path, declared in another file and module, is written as that enum, plain or
/// optional; a dotted type nothing declares stays as written (DS-1159).
TEST(TestKindReader, WritesAnEnumTypeWrittenByItsFullPathAsTheEnum) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
      {{"a.dd", "domain d {\n  module catalogue {\n    module enums {\n      enum mark { red, blue }\n    }\n  }\n}\n"},
       {"b.dd",
        "domain d {\n  module shop {\n    entity item {\n      attribute m: catalogue.enums.mark\n      attribute o: catalogue.enums.mark?\n"
        "      attribute x: catalogue.nothing\n    }\n  }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const Json entity = kinds.entity(trees[1], ParsedDd::first(trees[1].root(), "entity"), Scope("d", {}).within("shop"));
  EXPECT_EQ(entity["attributes"][0]["type"], Json::object({{"enum", "catalogue.enums.mark"}}));
  EXPECT_EQ(entity["attributes"][1]["type"], Json::object({{"enum", "catalogue.enums.mark"}}));
  EXPECT_EQ(entity["attributes"][1]["optional"], true);
  EXPECT_EQ(entity["attributes"][2]["type"], "catalogue.nothing");
}
