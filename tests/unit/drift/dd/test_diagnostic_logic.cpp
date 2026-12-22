#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/DiagnosticLogic.hpp"
#include "drift/dd/ReadError.hpp"

using drift::dd::DiagnosticLogic;
using drift::dd::Json;
using drift::dd::Names;
using drift::dd::Scope;

namespace {

/// The case of a diagnostic over `for o x`, as a check has it, and the predicates it applied.
Json logic(const std::string& body, Json* out_predicates = nullptr) {
  ParsedDd parsed;
  const auto trees = parsed.trees({{"a.dd", "domain d {\n  entity o : static { ref l -> o [0..*] attribute n: int }\n  definition two(a, b) { if a l b if b l a }\n"
                                            "  diagnostic W : warning { for o x " + body + " message \"{x}\" }\n}\n"}});
  const Names names(trees);
  DiagnosticLogic reader(trees, names);
  Json out = Json::object({{"for", Json::array({Json::object({{"var", "x"}, {"entity", "o"}})})}});
  std::vector<std::string> bound{"x"};
  reader.read(trees[0], ParsedDd::first(trees[0].root(), "diagnostic"), Scope("d", {}), out, bound);
  if (out_predicates) *out_predicates = reader.predicates("d");
  return out;
}

}  // namespace

TEST(TestDiagnosticLogic, AVariableTheWhereBringsIsABindingAndTheRestItsCondition) {
  const Json read = logic("where x l y, y.n > 1");
  EXPECT_EQ(read.at("for")[1].dump(), R"({"var":"y","in":{"path":["x","l"]}})");
  EXPECT_EQ(read.at("where").dump(), R"({"op":">","l":{"path":["y","n"]},"r":{"lit":1}})");
  EXPECT_FALSE(read.contains("assert"));
}

TEST(TestDiagnosticLogic, AClaimsVariableIsAnAnswerAndHoldsIsAlways) {
  const Json read = logic("holds x l y, y.n > 1");
  EXPECT_EQ(read.at("for").size(), 1u);
  EXPECT_EQ(read.at("assert").at("mode"), "always");
  EXPECT_EQ(read.at("assert").at("expr").at("quant"), "any");
}

TEST(TestDiagnosticLogic, ADefinitionIsAPredicateItsCasesJoinedByOr) {
  Json predicates;
  logic("where x l y never two(x, y)", &predicates);
  ASSERT_EQ(predicates.size(), 1u);
  EXPECT_EQ(predicates[0].at("name"), "two");
  EXPECT_EQ(predicates[0].at("expr").at("op"), "or");
}

TEST(TestDiagnosticLogic, RefusesAVariableNothingBinds) { EXPECT_THROW(logic("never y.n > 1"), drift::dd::ReadError); }
