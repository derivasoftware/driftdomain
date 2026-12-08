// The rules evaluated over the facts as ds evaluates them (DS-960, phase 2): the texts a binding points at, a formula's
// variables, the solver's answers in ds's order and E-RULE-BROKEN as ds writes it.
#include <gtest/gtest.h>

#include "FakeFacts.hpp"
#include "drift/dd/store/rules/Binder.hpp"
#include "drift/dd/store/rules/Evaluation.hpp"
#include "drift/dd/store/rules/Naming.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/Solver.hpp"
#include "drift/dd/store/rules/Texts.hpp"
#include "drift/dd/store/rules/Variables.hpp"

using namespace drift::dd::store::rules;

namespace {
Formula bound(const FakeFacts& facts, const std::string& id, const std::map<std::string, std::string>& clauses) {
  std::vector<RuleFinding> found;
  Formula f = *Binder(facts).bind(id, true, clauses, {}, found);
  Naming(facts).name(f);
  return f;
}
}  // namespace

TEST(TestTexts, KeepsEachTextAtOnePlace) {
  Texts texts;
  const std::string* a = texts.text("p@m::C");
  EXPECT_EQ(texts.text("p@m::C"), a);
  EXPECT_NE(texts.text("p@m::D"), a);
}

TEST(TestVariables, SlotsTheVariablesByNameAndOrdersBindingsAsMapsOfThem) {
  const FakeFacts facts;
  const Formula f = bound(facts, "p@m::r", {{"for", "class c"}, {"never", "c uses d, b uses d"}});
  const Variables v(f);
  EXPECT_EQ(v.size(), 3u);
  EXPECT_EQ(v.slotOf("b"), 0);
  EXPECT_EQ(v.slotOf("d"), 2);
  EXPECT_EQ(v.slotOf("x"), -1);
  const std::string c = "p@m::C", d = "p@m::D";
  EXPECT_TRUE(v.before({nullptr, &c, nullptr}, {nullptr, &d, nullptr}));
  EXPECT_TRUE(v.before({nullptr, &c, nullptr}, {nullptr, &c, &d}));  // fewer pairs, the same before: first
  EXPECT_FALSE(v.before({nullptr, &d, nullptr}, {&c, &d, nullptr}));  // b sorts before c
  EXPECT_EQ(v.pairs({nullptr, &c, &d}), (std::vector<std::pair<std::string, std::string>>{{"c", c}, {"d", d}}));
}

TEST(TestSolver, AnswersABodyInTheOrderTheFactsGiveIt) {
  FakeFacts facts;
  facts.pairs["uses"] = {{"p@m::D", "p@m::C"}, {"p@m::C", "p@m::D"}, {"p@m::C", "p@m::C"}};
  const Formula f = bound(facts, "p@m::r", {{"for", "class c"}, {"holds", "c uses d"}});
  const Variables v(f);
  const Resolver resolver(facts);
  Texts texts;
  Solver solver(facts, resolver, texts);
  const auto all = solver.solve(f.id, f.claims.front(), v, Variables::Bindings(v.size(), nullptr), false);
  ASSERT_EQ(all.size(), 3u);  // the holders by name, each one's targets as written
  EXPECT_EQ(*all[0][static_cast<std::size_t>(v.slotOf("c"))], "p@m::C");
  EXPECT_EQ(*all[0][static_cast<std::size_t>(v.slotOf("d"))], "p@m::D");
  EXPECT_EQ(*all[2][static_cast<std::size_t>(v.slotOf("c"))], "p@m::D");
  EXPECT_EQ(solver.solve(f.id, f.claims.front(), v, Variables::Bindings(v.size(), nullptr), true).size(), 1u);
  EXPECT_EQ(Solver::asCompared("draft"), "\"draft\"");
  EXPECT_EQ(Solver::asCompared("-2.5"), "-2.5");
  double n = 0;
  EXPECT_FALSE(Solver::number("2a", n));
}

TEST(TestSolver, ReadsFieldsFlagsAndContainment) {
  FakeFacts facts;
  facts.flagged_ = {"p@m::D"};
  const Resolver resolver(facts);
  Texts texts;
  Solver solver(facts, resolver, texts);
  const auto count = [&](const std::string& holds) {
    const Formula f = bound(facts, "p@m::r", {{"for", "class c"}, {"holds", holds}});
    const Variables v(f);
    std::size_t n = 0;
    for (const std::string& c : facts.members("class")) {
      Variables::Bindings b(v.size(), nullptr);
      b[static_cast<std::size_t>(v.slotOf("c"))] = texts.text(c);
      n += solver.solve(f.id, f.claims.front(), v, b, true).size();
    }
    return n;
  };
  EXPECT_EQ(count("c is abstract"), 1u);
  EXPECT_EQ(count("c in p@m"), 2u);
  EXPECT_EQ(count("c in p"), 2u);  // outward, as deep as the boxes go
  EXPECT_EQ(count("name(c) matches \"D$\""), 1u);
  EXPECT_EQ(count("kind(c) = \"class\""), 2u);
  EXPECT_EQ(count("c.status = \"draft\""), 0u);  // a field a class does not write reads ""
  EXPECT_EQ(count("c.status = \"\""), 2u);
}

TEST(TestEvaluation, ToldEachSubjectThatBreaksARuleAsDsTellsIt) {
  FakeFacts facts;
  const Resolver resolver(facts);
  std::vector<RuleFinding> out;
  Evaluation evaluation(facts, resolver);
  evaluation.evaluate(bound(facts, "p@m::uses", {{"for", "class c"}, {"never", "c uses d"}}), out);
  evaluation.evaluate(bound(facts, "p@m::used", {{"for", "class c"}, {"holds", "d uses c"}}), out);
  evaluation.evaluate(bound(facts, "p@m::two", {{"for", "class c"}, {"holds", "c uses d"}, {"never", "c uses d"}}), out);
  ASSERT_EQ(out.size(), 2u);  // a rule of two claims is not evaluated
  EXPECT_EQ(out[0].message, "p@m::uses is broken for c = p@m::C: d = p@m::D");
  EXPECT_EQ(out[1].message, "p@m::used is broken for c = p@m::C");
  EXPECT_EQ(out[1].code, "E-RULE-BROKEN");
  EXPECT_EQ(out[1].subject, "p@m::used");
}

TEST(TestEvaluation, LeavesARuleThatAppliesADefinitionUntilDefinitionsAreEvaluated) {
  FakeFacts facts;
  const Resolver resolver(facts);
  std::vector<RuleFinding> out;
  Evaluation evaluation(facts, resolver);
  evaluation.evaluate(bound(facts, "p@m::holds", {{"for", "class c"}, {"holds", "reaches(c, d)"}}), out);
  evaluation.evaluate(bound(facts, "p@m::not", {{"for", "class c"}, {"where", "c uses d"}, {"never", "not reaches(c, d)"}}), out);
  EXPECT_TRUE(out.empty());
}

TEST(TestEvaluation, LeavesARuleThatWritesArgUnevaluated) {
  FakeFacts facts;
  const Resolver resolver(facts);
  std::vector<RuleFinding> out;
  Evaluation(facts, resolver).evaluate(bound(facts, "p@m::args", {{"for", "class c"}, {"holds", "arg(c, msg, v)"}}), out);
  EXPECT_TRUE(out.empty());
}

TEST(TestEvaluation, TellsTenAndThenHowManyMore) {
  FakeFacts facts;
  for (int i = 0; i < 12; ++i) facts.entities["p@m::K" + std::to_string(10 + i)] = "class";
  const Resolver resolver(facts);
  std::vector<RuleFinding> out;
  Evaluation(facts, resolver).evaluate(bound(facts, "p@m::r", {{"for", "class c"}, {"holds", "c is abstract"}}), out);
  ASSERT_EQ(out.size(), 11u);
  EXPECT_EQ(out[0].message, "p@m::r is broken for c = p@m::C");
  EXPECT_EQ(out[10].message, "p@m::r is broken 4 more times");
}
