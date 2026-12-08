#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/CheckReader.hpp"
#include "drift/dd/KindReader.hpp"
#include "drift/dd/Names.hpp"

using drift::dd::CheckReader;
using drift::dd::Json;
using drift::dd::KindReader;
using drift::dd::Names;
using drift::dd::Scope;

/// A check's bindings in order, a later one reading those before it; its message and its assertion as written.
TEST(TestCheckReader, ReadsACheckAndItsBindings) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd",
                     "domain d {\n  entity c {\n    ref inherits -> c [0..*]\n  }\n  check W : warning {\n    for group g of c x by "
                     "x.name, y in rest(g)\n"
                     "    message \"{y} again\"\n  }\n  check E : error {\n    for cycle k in inherits of c\n    never empty(k)\n  }\n"
                     "  predicate p(c a) :\n    empty(a.inherits)\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const CheckReader checks(names, kinds);
  const std::vector<TSNode> found = drift::dd::SyntaxTree::named(ParsedDd::first(trees[0].root(), "domain"), {"check"});
  const Json group = checks.check(trees[0], found[0], Scope("d", {}));
  EXPECT_EQ(
      group["for"].dump(),
      R"([{"var":"g","groups":{"entity":"c","member":"x","by":{"path":["x","name"]}}},{"var":"y","in":{"call":"rest","args":[{"path":["g"]}]}}])");
  EXPECT_EQ(group["message"], "{y} again");
  const Json cycle = checks.check(trees[0], found[1], Scope("d", {}));
  EXPECT_EQ(cycle["for"][0]["cycles"].dump(), R"({"entity":"c","ref":"inherits"})");
  EXPECT_EQ(cycle["assert"]["mode"], "never");
  const Json predicate = checks.predicate(trees[0], ParsedDd::first(trees[0].root(), "predicate"), Scope("d", {}));
  EXPECT_EQ(predicate["params"].dump(), R"([{"var":"a","entity":"c"}])");
}

/// In a check no instance is in sight to read an attribute from by its bare name: a bare enum value is the enum's, even
/// where an attribute of the domain is called so (verification's test and its method's test, DS-964); in a rule, an
/// instance's, the attribute.
TEST(TestCheckReader, ABareEnumValueInACheckIsTheEnumsThoughAnAttributeIsCalledSo) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd",
                     "domain d {\n  enum method { test, review }\n  entity v {\n    attribute method: method\n"
                     "    attribute test: text?\n  }\n  check W : warning {\n    for v x where x.method == test\n"
                     "    never empty(x.name)\n  }\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  const CheckReader checks(names, kinds);
  const Json check = checks.check(trees[0], ParsedDd::first(ParsedDd::first(trees[0].root(), "domain"), "check"), Scope("d", {}));
  EXPECT_EQ(check["where"].dump(), R"({"op":"==","l":{"path":["x","method"]},"r":{"enum":"test"}})");
  const TSNode where = drift::dd::SyntaxTree::field(ParsedDd::first(trees[0].root(), "check"), "where");
  EXPECT_EQ(kinds.expressions(trees[0], Scope("d", {}), {"x"}).of(where).dump(),
            R"({"op":"==","l":{"path":["x","method"]},"r":{"path":["test"]}})");  // as a rule reads it
}
