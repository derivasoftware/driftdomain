// The rules and definitions evaluated over the facts as ds evaluates them (DS-960, phases 2 and 3): the texts a binding
// points at, a formula's variables, the solver's answers in ds's order, what a definition holds for, its strata, and
// E-RULE-BROKEN as ds writes it.
#include <gtest/gtest.h>

#include "FakeFacts.hpp"
#include "drift/dd/store/rules/Binder.hpp"
#include "drift/dd/store/rules/DistinctAnswers.hpp"
#include "drift/dd/store/rules/Evaluation.hpp"
#include "drift/dd/store/rules/Extension.hpp"
#include "drift/dd/store/rules/Naming.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/Solver.hpp"
#include "drift/dd/store/rules/Strata.hpp"
#include "drift/dd/store/rules/Texts.hpp"
#include "drift/dd/store/rules/Variables.hpp"

using namespace drift::dd::store::rules;

namespace {
Formula bound(const FakeFacts& facts, const std::string& id, const std::map<std::string, std::string>& clauses,
              const std::vector<std::string>& parameters = {}) {
  std::vector<RuleFinding> found;
  Formula f = *Binder(facts).bind(id, parameters.empty(), clauses, parameters, found);
  Naming(facts).name(f);
  return f;
}

// every formula evaluated, what is said in order
std::vector<std::string> evaluated(const FakeFacts& facts, const std::vector<Formula>& written) {
  std::map<std::string, Formula> formulas;
  for (const Formula& f : written) formulas.emplace(f.id, f);
  const Resolver resolver(facts);
  std::set<std::string> invalid;
  std::vector<RuleFinding> out;
  Evaluation(facts, resolver, formulas).run(invalid, out);
  std::vector<std::string> said;
  for (const RuleFinding& f : out) said.push_back(f.code + " " + f.message);
  return said;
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
  const std::map<std::string, Extension> derived;
  Solver solver(facts, resolver, texts, derived);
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

TEST(TestSolver, SolvesASetCheapestFirstAndOneAnswerForEachTupleOfItsSlots) {
  FakeFacts facts;
  facts.pairs["uses"] = {{"p@m::D", "p@m::C"}, {"p@m::C", "p@m::D"}, {"p@m::C", "p@m::C"}};
  const Formula f = bound(facts, "p@m::r", {{"for", "class c"}, {"holds", "c uses d, d uses e, e is class"}});
  const Variables v(f);
  const Resolver resolver(facts);
  Texts texts;
  const std::map<std::string, Extension> derived;
  Solver solver(facts, resolver, texts, derived);
  const auto set = [&](const std::vector<Variables::Bindings>& answers) {
    std::set<std::vector<std::string>> out;
    for (const auto& a : answers) {
      std::vector<std::string> row;
      for (const std::string* b : a) row.push_back(b ? *b : "");
      out.insert(row);
    }
    return out;
  };
  const Variables::Bindings none(v.size(), nullptr);
  const auto all = solver.solve(f.id, f.claims.front(), v, none, false);
  EXPECT_EQ(set(solver.solve(f.id, f.claims.front(), v, none, false, true)), set(all));  // the same answers, in any order
  const std::size_t before = solver.steps();
  const auto distinct = solver.solveDistinct(f.id, f.claims.front(), v, {v.slotOf("c")}, nullptr);
  EXPECT_GT(solver.steps(), before);
  ASSERT_EQ(distinct.size(), 2u);  // one answer for C, one for D
  EXPECT_NE(distinct[0][static_cast<std::size_t>(v.slotOf("c"))], distinct[1][static_cast<std::size_t>(v.slotOf("c"))]);
}

TEST(TestSolver, ReadsFieldsFlagsAndContainment) {
  FakeFacts facts;
  facts.flagged_ = {"p@m::D"};
  const Resolver resolver(facts);
  Texts texts;
  const std::map<std::string, Extension> derived;
  Solver solver(facts, resolver, texts, derived);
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

// DS-1113: the solver keeps what it compiles by the body's address, and a formula freed leaves its address to the
// next. A body written where another was is answered as itself: the address made the same on purpose, one body
// assigned over the other, so no allocator decides whether the test sees the reuse.
TEST(TestSolver, AnswersABodyWrittenWhereAnotherWasAsThatBody) {
  const FakeFacts facts;
  const Resolver resolver(facts);
  Texts texts;
  const std::map<std::string, Extension> derived;
  Solver solver(facts, resolver, texts, derived);
  std::vector<Literal> body;  // the one place every body below is written in
  const auto count = [&](const std::string& holds) {
    const Formula f = bound(facts, "p@m::r", {{"for", "class c"}, {"holds", holds}});
    const Variables v(f);
    body = f.claims.front();
    std::size_t n = 0;
    for (const std::string& c : facts.members("class")) {
      Variables::Bindings b(v.size(), nullptr);
      b[static_cast<std::size_t>(v.slotOf("c"))] = texts.text(c);
      n += solver.solve(f.id, body, v, b, true).size();
    }
    return n;
  };
  EXPECT_EQ(count("c is abstract"), 0u);
  EXPECT_EQ(count("c in p"), 2u);  // more terms than the body before: read past what was compiled for it
  EXPECT_EQ(count("c uses p@m::D"), 1u);
  EXPECT_EQ(count("c uses p@m::C"), 0u);  // as many terms, another constant: the one before answered
}

TEST(TestExtension, KeepsEachTupleOnceInTheOrderOfItsNames) {
  Extension e;
  EXPECT_EQ(e.arity(), 0u);
  EXPECT_TRUE(e.insert({"p@m::D", "p@m::C"}));
  EXPECT_TRUE(e.insert({"p@m::C", "p@m::D"}));
  EXPECT_FALSE(e.insert({"p@m::C", "p@m::D"}));
  EXPECT_EQ(e.size(), 2u);
  EXPECT_EQ(e.arity(), 2u);
  EXPECT_EQ(e.rows().begin()->front(), "p@m::C");
}

TEST(TestExtension, FindsTheTuplesThatBeginWithANameAndThoseWithANameAtAPlace) {
  Extension e;
  for (const Extension::Tuple& t : std::vector<Extension::Tuple>{{"b", "x"}, {"a", "y"}, {"a", "x"}, {"c", "x"}}) e.insert(t);
  EXPECT_EQ(e.inserted(0), (Extension::Tuple{"b", "x"}));
  EXPECT_EQ(e.inserted(2), (Extension::Tuple{"a", "x"}));
  std::vector<Extension::Tuple> a;
  for (auto it = e.lowerBound("a"); it != e.rows().end() && it->front() == "a"; ++it) a.push_back(*it);
  EXPECT_EQ(a, (std::vector<Extension::Tuple>{{"a", "x"}, {"a", "y"}}));  // in the order a full pass meets them
  EXPECT_EQ(*e.lowerBound("bb"), (Extension::Tuple{"c", "x"}));
  EXPECT_EQ(e.with(1, "x"), (std::vector<std::size_t>{0, 2, 3}));
  e.insert({"d", "x"});
  EXPECT_EQ(e.with(1, "x"), (std::vector<std::size_t>{0, 2, 3, 4}));  // brought up to date
  EXPECT_TRUE(e.with(0, "z").empty());
  EXPECT_TRUE(e.with(5, "x").empty());
}

TEST(TestDistinctAnswers, TellsABindingWhoseSlotsWereAnswered) {
  Texts texts;
  const std::string* a = texts.text("a");
  const std::string* b = texts.text("b");
  const std::string* y = texts.text("y");
  DistinctAnswers distinct({0});
  EXPECT_FALSE(distinct.bound({nullptr, y}));
  EXPECT_FALSE(distinct.answered({a, nullptr}));
  EXPECT_TRUE(distinct.keep({a, y}));
  EXPECT_FALSE(distinct.keep({a, nullptr}));  // the same slot: not the first
  EXPECT_TRUE(distinct.answered({a, nullptr}));
  EXPECT_FALSE(distinct.answered({b, y}));
  const std::string elsewhere = "a";  // the same text kept at another place: the same answer
  EXPECT_TRUE(distinct.answered({&elsewhere, nullptr}));
  EXPECT_FALSE(distinct.keep({&elsewhere, y}));
}

TEST(TestFacts, CountsWhatTheSolverWeighsALiteralBy) {
  FakeFacts facts;
  facts.pairs["uses"] = {{"p@m::D", "p@m::C"}, {"p@m::C", "p@m::D"}, {"p@m::C", "p@m::C"}};
  const Facts& read = facts;
  EXPECT_EQ(read.pairs("uses"), 3u);
  EXPECT_EQ(read.count("class"), 2u);
  EXPECT_EQ(read.heldCount("p"), 5u);  // p@m, and the four things p@m holds
  EXPECT_EQ(read.heldCount("p@m::C"), 0u);
  EXPECT_EQ(read.declaredIn("REQ-00001-1"), "");  // a box it is declared in: none unless the facts say
}

TEST(TestStrata, OrdersAStratumByWhatEachAppliesAndNoneWithRecursion) {
  FakeFacts facts;
  for (const char* d : {"p@m::base", "p@m::top", "p@m::rec"}) facts.entities[d] = "definition";
  std::map<std::string, Formula> formulas;
  for (const Formula& f : {bound(facts, "p@m::top", {{"if", "base(a, b)"}}, {"a", "b"}), bound(facts, "p@m::base", {{"if", "a uses b"}}, {"a", "b"}),
                           bound(facts, "p@m::rec", {{"if", "a uses b; a uses m, rec(m, b)"}}, {"a", "b"})})
    formulas.emplace(f.id, f);
  const Resolver resolver(facts);
  const Strata strata(formulas, resolver);
  EXPECT_EQ(strata.dependencyOrder({"p@m::top", "p@m::base"}), (std::vector<std::string>{"p@m::base", "p@m::top"}));
  EXPECT_TRUE(strata.dependencyOrder({"p@m::rec"}).empty());
}

TEST(TestStrata, PlacesADefinitionAboveWhatItNegatesAndRefusesANegationThroughRecursion) {
  FakeFacts facts;
  for (const char* d : {"p@m::base", "p@m::top", "p@m::odd"}) facts.entities[d] = "definition";
  std::map<std::string, Formula> formulas;
  for (const Formula& f : {bound(facts, "p@m::base", {{"if", "a uses b"}}, {"a", "b"}),
                           bound(facts, "p@m::top", {{"if", "a uses b, not base(b, a)"}}, {"a", "b"}),
                           bound(facts, "p@m::odd", {{"if", "a uses b, not odd(b, a)"}}, {"a", "b"}),
                           bound(facts, "p@m::r", {{"for", "class c"}, {"holds", "odd(c, d)"}})})
    formulas.emplace(f.id, f);
  const Resolver resolver(facts);
  Strata strata(formulas, resolver);
  std::set<std::string> invalid;
  EXPECT_EQ(strata.stratify(invalid), (std::vector<std::string>{"p@m::odd"}));
  EXPECT_EQ(invalid, (std::set<std::string>{"p@m::odd", "p@m::r"}));  // the rule rests on it
  const auto levels = strata.levels(invalid);
  EXPECT_EQ(levels.at(0), (std::vector<std::string>{"p@m::base"}));
  EXPECT_EQ(levels.at(1), (std::vector<std::string>{"p@m::top"}));
  EXPECT_EQ(strata.definitionOf("p@m::r", "base"), "p@m::base");
  EXPECT_EQ(strata.definitionOf("p@m::r", "nothing"), "");
}

TEST(TestEvaluation, TellsEachSubjectThatBreaksARuleAsDsTellsIt) {
  const FakeFacts facts;
  EXPECT_EQ(evaluated(facts, {bound(facts, "p@m::uses", {{"for", "class c"}, {"never", "c uses d"}}),
                              bound(facts, "p@m::used", {{"for", "class c"}, {"holds", "d uses c"}}),
                              bound(facts, "p@m::two", {{"for", "class c"}, {"holds", "c uses d"}, {"never", "c uses d"}})}),
            (std::vector<std::string>{"E-RULE-BROKEN p@m::used is broken for c = p@m::C",  // a rule of two claims is not evaluated
                                      "E-RULE-BROKEN p@m::uses is broken for c = p@m::C: d = p@m::D"}));
}

TEST(TestEvaluation, ComputesTheDefinitionsARuleAppliesAndTellsWhatItWentThrough) {
  FakeFacts facts;
  facts.pairs["uses"] = {{"p@m::C", "p@m::D"}, {"p@m::D", "p@m::r"}};
  facts.entities["p@m::r"] = "class";
  EXPECT_EQ(evaluated(facts, {bound(facts, "p@m::reaches", {{"if", "a uses b; a uses m, reaches(m, b)"}}, {"a", "b"}),
                              bound(facts, "p@m::far", {{"for", "class c"}, {"never", "reaches(c, d), not c uses d"}}),
                              bound(facts, "p@m::near", {{"for", "class c"}, {"holds", "reaches(c, d)"}})}),
            (std::vector<std::string>{"E-RULE-BROKEN p@m::far is broken for c = p@m::C: d = p@m::r (reaches: m = p@m::D)",
                                      "E-RULE-BROKEN p@m::near is broken for c = p@m::r"}));
}

TEST(TestEvaluation, AnswersWhatACallPasses) {
  FakeFacts facts;
  facts.args = {{"p@m::C", {{"msg", "50"}, {"tag", "\"a\""}}}, {"p@m::D", {{"msg", "n"}}}};
  EXPECT_EQ(evaluated(facts, {bound(facts, "p@m::passes", {{"for", "class c"}, {"holds", "arg(c, msg, v)"}})}),
            (std::vector<std::string>{"E-RULE-BROKEN p@m::passes is broken for c = p@m::D"}));  // n is no value as written
}

TEST(TestEvaluation, PlacesABreachOnTheFirstThingTheRuleRangesOverAndTheCountOnTheRule) {
  FakeFacts facts;
  for (int i = 0; i < 12; ++i) facts.entities["p@m::K" + std::to_string(10 + i)] = "class";
  std::map<std::string, Formula> formulas;
  for (const Formula& f : {bound(facts, "p@m::r", {{"for", "class c, class d"}, {"holds", "c is abstract"}})}) formulas.emplace(f.id, f);
  const Resolver resolver(facts);
  std::set<std::string> invalid;
  std::vector<RuleFinding> out;
  Evaluation(facts, resolver, formulas).run(invalid, out);
  ASSERT_EQ(out.size(), 11u);
  EXPECT_EQ(out[0].message, "p@m::r is broken for c = p@m::C, d = p@m::C");
  EXPECT_EQ(out[0].at, "p@m::C");  // c: the first range, not d
  EXPECT_EQ(out[0].subject, "p@m::r");
  EXPECT_EQ(out[10].at, "");  // how many more: on the rule
}

TEST(TestEvaluation, TellsTenAndThenHowManyMore) {
  FakeFacts facts;
  for (int i = 0; i < 12; ++i) facts.entities["p@m::K" + std::to_string(10 + i)] = "class";
  const auto said = evaluated(facts, {bound(facts, "p@m::r", {{"for", "class c"}, {"holds", "c is abstract"}})});
  ASSERT_EQ(said.size(), 11u);
  EXPECT_EQ(said[0], "E-RULE-BROKEN p@m::r is broken for c = p@m::C");
  EXPECT_EQ(said[10], "E-RULE-BROKEN p@m::r is broken 4 more times");
}
