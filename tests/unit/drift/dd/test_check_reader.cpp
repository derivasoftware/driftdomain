#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/CheckReader.hpp"
#include "drift/dd/KindReader.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/ReadError.hpp"

using drift::dd::CheckReader;
using drift::dd::Json;
using drift::dd::KindReader;
using drift::dd::Names;
using drift::dd::ReadError;
using drift::dd::Scope;

/// A diagnostic's bindings in order, a later one reading those before it; its message and its assertion as written.
TEST(TestCheckReader, ReadsADiagnosticAndItsBindings) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd",
                     "domain d {\n  entity c {\n    ref inherits -> c [0..*]\n  }\n  diagnostic W : warning {\n    for group g of c x by "
                     "x.name, y in rest(g)\n"
                     "    message \"{y} again\"\n  }\n  diagnostic E : error {\n    for cycle k in inherits of c\n    never count(k) = 0\n  }\n"
                     "  predicate p(c a) :\n    empty(a.inherits)\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  drift::dd::DiagnosticLogic logic(trees, names);
  const CheckReader checks(names, kinds, logic);
  const std::vector<TSNode> found = drift::dd::SyntaxTree::named(ParsedDd::first(trees[0].root(), "domain"), {"diagnostic"});
  const Json group = checks.diagnosticCase(trees[0], found[0], Scope("d", {}));
  EXPECT_EQ(
      group["for"].dump(),
      R"([{"var":"g","groups":{"entity":"c","member":"x","by":{"path":["x","name"]}}},{"var":"y","in":{"call":"rest","args":[{"path":["g"]}]}}])");
  EXPECT_EQ(group["message"], "{y} again");
  const Json cycle = checks.diagnosticCase(trees[0], found[1], Scope("d", {}));
  EXPECT_EQ(cycle["for"][0]["cycles"].dump(), R"({"entity":"c","ref":"inherits"})");
  EXPECT_EQ(cycle["assert"]["mode"], "never");
  const Json predicate = checks.predicate(trees[0], ParsedDd::first(trees[0].root(), "predicate"), Scope("d", {}));
  EXPECT_EQ(predicate["params"].dump(), R"([{"var":"a","entity":"c"}])");
}

/// In a diagnostic no instance is in sight to read an attribute from by its bare name: a bare enum value is the enum's, even
/// where an attribute of the domain is called so (verification's test and its method's test, DS-964); in a rule, an
/// instance's, the attribute.
TEST(TestCheckReader, ABareEnumValueInADiagnosticIsTheEnumsThoughAnAttributeIsCalledSo) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd",
                     "domain d {\n  enum method { test, review }\n  entity v {\n    attribute method: method\n"
                     "    attribute test: text?\n  }\n  diagnostic W : warning {\n    for v x where x.method = test\n"
                     "    holds written(x.name)\n  }\n  predicate p(v x): x.method == test\n}\n"}});
  const Names names(trees);
  const KindReader kinds(names);
  drift::dd::DiagnosticLogic logic(trees, names);
  const CheckReader checks(names, kinds, logic);
  const Json check = checks.diagnosticCase(trees[0], ParsedDd::first(ParsedDd::first(trees[0].root(), "domain"), "diagnostic"), Scope("d", {}));
  EXPECT_EQ(check["where"].dump(), R"({"op":"==","l":{"path":["x","method"]},"r":{"enum":"test"}})");
  const TSNode rule = drift::dd::SyntaxTree::field(ParsedDd::first(trees[0].root(), "predicate"), "expression");
  EXPECT_EQ(kinds.expressions(trees[0], Scope("d", {}), {"x"}).of(rule).dump(),
            R"({"op":"==","l":{"path":["x","method"]},"r":{"path":["test"]}})");  // as an entity's rule reads it
}

/// DS-1054: the grammar reads a diagnostic's clauses as a repeat; the reader holds them to the order the grammar's seq of
/// optionals held, each once, so the .dd texts read are today's: a clause written twice, or before one it follows, is
/// refused, the clause named, at its line.
class TestCheckClauses : public ::testing::Test {
 protected:
  /// The clauses in their order, each as a diagnostic over `c x` writes it.
  static std::vector<std::string> clauses() {
    return {"where count(x.inherits) = 0",
            "never count(x.inherits) = 0",
            "values { n: count(x.inherits) }",
            "report at x",
            "place at x",
            "binds x",
            "message \"m\""};
  }
  /// The diagnostic written with these clauses after its for, read; the reader's refusal, or "" when read.
  static std::string read(const std::vector<std::string>& written) {
    std::string body;
    for (const std::string& w : written) body += "    " + w + "\n";
    ParsedDd parsed;
    const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
        {{"a.dd", "domain d {\n  entity c {\n    ref inherits -> c [0..*]\n  }\n  diagnostic W : warning {\n    for c x\n" + body + "  }\n}\n"}});
    const Names names(trees);
    const KindReader kinds(names);
    const TSNode check = drift::dd::SyntaxTree::named(ParsedDd::first(trees[0].root(), "domain"), {"diagnostic"})[0];
    try {
      drift::dd::DiagnosticLogic logic(trees, names);
      CheckReader(names, kinds, logic).diagnosticCase(trees[0], check, Scope("d", {}));
    } catch (const ReadError& e) {
      return e.what();
    }
    return "";
  }
};

TEST_F(TestCheckClauses, ReadsEveryClauseInItsOrder) {
  EXPECT_EQ(read(clauses()), "");
  EXPECT_EQ(read({"holds count(x.inherits) = 0", "message \"m\""}), "");
}

TEST_F(TestCheckClauses, RefusesAClauseWrittenTwice) {
  for (const std::string& c : clauses()) {
    const std::string said = read({c, c});
    EXPECT_NE(said.find("twice: a diagnostic writes each clause once"), std::string::npos) << c << ": " << said;
  }
  EXPECT_NE(read({"never count(x.inherits) = 0", "holds count(x.inherits) = 0"}).find("writes holds/never twice"), std::string::npos);
}

TEST_F(TestCheckClauses, RefusesAClauseWrittenBeforeOneItFollows) {
  const std::vector<std::string> all = clauses();
  const std::vector<std::string> names = {"where", "holds/never", "values", "report at", "place at", "binds", "message"};
  for (std::size_t i = 0; i < all.size(); ++i)
    for (std::size_t j = i + 1; j < all.size(); ++j) {
      const std::string said = read({all[j], all[i]});
      EXPECT_NE(said.find("a.dd:8:5: diagnostic W writes " + names[i] + " after " + names[j]), std::string::npos) << said;
    }
}
