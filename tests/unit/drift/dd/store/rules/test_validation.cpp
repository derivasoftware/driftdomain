// The rule language's validation in the runtime (DS-960), class by class, over a language and a model written by hand.
#include <gtest/gtest.h>

#include <algorithm>

#include "FakeFacts.hpp"
#include "drift/dd/store/rules/Binder.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Naming.hpp"
#include "drift/dd/store/rules/Reads.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/Rules.hpp"
#include "drift/dd/store/rules/Safety.hpp"
#include "drift/dd/store/rules/Spelling.hpp"
#include "drift/dd/store/rules/Vacuity.hpp"
#include "drift/dd/store/rules/Validator.hpp"
#include "drift/dd/store/rules/Words.hpp"

using namespace drift::dd::store::rules;

namespace {
std::vector<std::string> messages(const std::vector<Finding>& found) {
  std::vector<std::string> out;
  for (const Finding& f : found) out.push_back(f.code + " " + f.message);
  return out;
}
Formula bound(const FakeFacts& facts, std::map<std::string, std::string> clauses, bool rule = true,
              std::vector<std::string> parameters = {}) {
  std::vector<Finding> out;
  Formula f = *Binder(facts).bind(rule ? "p@m::r" : "p@m::reaches", rule, clauses, parameters, out);
  Naming(facts).name(f);
  return f;
}
}  // namespace

TEST(TestNames, ReadsTheRuleLanguagesNames) {
  EXPECT_TRUE(Names::qualified("p@m"));
  EXPECT_TRUE(Names::qualified("m::C"));
  EXPECT_FALSE(Names::qualified("c"));
  EXPECT_TRUE(Names::id("REQ-00001-1"));
  EXPECT_FALSE(Names::id("REQ-00001"));
  EXPECT_TRUE(Names::artefact("REQ-00001"));
  EXPECT_EQ(Names::stem("REQ-00001-2"), "REQ-00001");
  EXPECT_EQ(Names::outer("p@m::C"), "p@m");
  EXPECT_EQ(Names::outer("p@m"), "p@");
  EXPECT_EQ(Names::outer("p@"), "");
  EXPECT_EQ(Names::outer("app@core@"), "app@");
  EXPECT_EQ(Names::qualify("p@", "m"), "p@m");
  EXPECT_EQ(Names::qualify("p@m", "C"), "p@m::C");
}

TEST(TestResolver, FindsABareNameFromTheScopeOutwardAndAQualifiedOneAsWritten) {
  const FakeFacts facts;
  const Resolver r(facts);
  EXPECT_EQ(r.resolve("C", "p@m::C"), "p@m::C");
  EXPECT_EQ(r.resolve("m", "p@m::C"), "p@m");
  EXPECT_EQ(r.resolve("p@m::D", "x@"), "p@m::D");
  EXPECT_EQ(r.resolve("m::D", "p@m"), "p@m::D");
  EXPECT_EQ(r.resolve("REQ-00001-1", "p@m"), "REQ-00001-1");
  EXPECT_EQ(r.resolve("Nothing", "p@m"), "");
  EXPECT_EQ(r.resolve("q@m::C", "p@m"), "");
}

TEST(TestSpelling, TellsWordsOneEditApart) {
  EXPECT_TRUE(Spelling::oneEditApart("status", "statsu"));
  EXPECT_TRUE(Spelling::oneEditApart("status", "stats"));
  EXPECT_TRUE(Spelling::oneEditApart("status", "statuss"));
  EXPECT_TRUE(Spelling::oneEditApart("status", "statis"));
  EXPECT_FALSE(Spelling::oneEditApart("status", "status"));
  EXPECT_FALSE(Spelling::oneEditApart("status", "sutats"));
}

TEST(TestBinder, ReadsEachClauseAsDsBindsIt) {
  const FakeFacts facts;
  std::vector<Finding> out;
  const auto f = Binder(facts).bind("p@m::r", true,
                                    {{"for", "class c; module m"}, {"where", "c uses d; c is abstract"}, {"holds", "c uses d; d uses c"}},
                                    {}, out);
  ASSERT_TRUE(f);
  EXPECT_EQ(f->ranges.size(), 2u);
  EXPECT_EQ(f->where.size(), 2u);
  EXPECT_EQ(f->where[1].form, Literal::Form::Flag);
  EXPECT_EQ(f->claims.size(), 2u);  // each line of a holds a claim of its own
  EXPECT_FALSE(f->never);
  EXPECT_TRUE(out.empty());
}

TEST(TestBinder, SaysAClauseThatDoesNotParseAtTheRule) {
  const FakeFacts facts;
  std::vector<Finding> out;
  EXPECT_FALSE(Binder(facts).bind("p@m::r", true, {{"for", "class c"}, {"holds", "c = = d"}}, {}, out));
  EXPECT_EQ(messages(out), std::vector<std::string>{"E-SYNTAX p@m::r does not parse: unexpected `=` at column 5 of its holds"});
  EXPECT_EQ(out[0].subject, "p@m::r");
}

TEST(TestNaming, MakesAOneWordNameTheEntityItNames) {
  const FakeFacts facts;
  const Formula f = bound(facts, {{"for", "rule r"}, {"holds", "r satisfies REQ-00001-1, c in p, c is class"}});
  EXPECT_FALSE(f.claims[0][0].terms[1].variable);  // an artefact's id, taken by a relation
  EXPECT_FALSE(f.claims[0][1].terms[1].variable);  // a top entity's name, taken by an in, used once
  EXPECT_TRUE(f.claims[0][1].terms[0].variable);
  const Formula twice = bound(facts, {{"for", "rule r"}, {"holds", "c in p, d in p"}});
  EXPECT_TRUE(twice.claims[0][0].terms[1].variable);  // a top entity's name used in two literals is a variable
  const Formula compared = bound(facts, {{"for", "rule r"}, {"holds", "x = REQ-00001-1"}});
  EXPECT_FALSE(compared.claims[0][0].terms[1].variable);
}

TEST(TestSafety, BindsWhatPositiveLiteralsBindAndSaysWhatNoneDoes) {
  const FakeFacts facts;
  const Formula f = bound(facts, {{"for", "class c"}, {"holds", "not c uses d, x.title = c.title, c.status = draft"}});
  std::set<std::string> b{"c"}, told;
  std::vector<Finding> out;
  EXPECT_FALSE(Safety::check("p@m::r", f.claims[0], Safety::usedAgain({&f.claims[0]}, {"c"}), b, told, out));
  EXPECT_EQ(messages(out), (std::vector<std::string>{
                               "E-RULE-UNSAFE p@m::r leaves the variable 'd' unbound: a negation or a comparison tests only what a "
                               "positive literal binds",
                               "E-RULE-UNSAFE p@m::r leaves the variable 'x' unbound: a negation or a comparison tests only what a "
                               "positive literal binds",
                               "E-RULE-UNSAFE p@m::r leaves the variable 'draft' unbound: a negation or a comparison tests only what a "
                               "positive literal binds; if it is a text, write \"draft\""}));
}

TEST(TestReads, SaysAMisspeltFieldAndAValueAClosedFieldNeverIs) {
  const FakeFacts facts;
  const Formula f = bound(facts, {{"for", "class c"}, {"holds", "c.statsu = \"x\", c.status = \"final\", c.status = \"draft\", "
                                                                "kind(c) = \"klass\", c.nte = \"y\", c.zzz = \"y\""}});
  std::vector<Finding> out;
  for (const Literal& l : f.claims[0]) Reads(facts).check("p@m::r", l, out);
  EXPECT_EQ(messages(out), (std::vector<std::string>{
                               "E-RULE-UNKNOWN p@m::r reads the field 'statsu', which no kind declares and nothing writes: it looks "
                               "like a misspelling of 'status'",
                               "E-RULE-UNKNOWN p@m::r compares c.status with \"final\", which it never is",
                               "E-RULE-UNKNOWN p@m::r compares kind(c) with \"klass\", which it never is",
                               "E-RULE-UNKNOWN p@m::r reads the field 'nte', which no kind declares and nothing writes: it looks like "
                               "a misspelling of 'note'"}));
}

TEST(TestWords, SaysWhatALiteralNamesThatNothingDeclares) {
  const FakeFacts facts;
  const Formula d = bound(facts, {{"if", "a uses b"}}, false, {"a", "b"});
  const std::map<std::string, Formula> formulas{{"p@m::reaches", d}};
  const Resolver resolver(facts);
  const Formula f = bound(facts, {{"for", "class c"},
                                  {"holds", "c likes d, c is widget, name(c) matches \"[\", name(c) matches 3, reaches(c), "
                                            "nowhere(c, d), c uses p@m::Nope, c satisfies REQ-00009-1"}});
  std::vector<Finding> out;
  for (const Literal& l : f.claims[0]) Words(facts, resolver, formulas).check("p@m::r", l, out);
  ASSERT_EQ(out.size(), 8u);
  EXPECT_EQ(out[0].message, "p@m::r names the relation 'likes', which the metamodel does not declare");
  EXPECT_EQ(out[1].message, "p@m::r names the kind 'widget', which is no kind of the language");
  EXPECT_EQ(out[2].code, "E-RULE-PATTERN");
  EXPECT_EQ(out[2].message.rfind("p@m::r matches against \"[\", which does not compile: ", 0), 0u);
  EXPECT_EQ(out[3].message, "p@m::r matches against '3', which is no string: write the pattern in quotes");
  EXPECT_EQ(messages({out[4]})[0], "E-RULE-ARITY p@m::r applies p@m::reaches to 1 arguments; it takes 2");
  EXPECT_EQ(out[5].message, "p@m::r applies 'nowhere', which no definition in scope declares");
  EXPECT_EQ(out[6].message, "p@m::r names 'p@m::Nope', which nothing declares");
  EXPECT_EQ(out[7].message, "p@m::r names 'REQ-00009-1', which nothing declares");
}

TEST(TestVacuity, SaysARelationLiteralThatCanNeverMatch) {
  const FakeFacts facts;
  const Resolver resolver(facts);
  const Formula f = bound(facts, {{"for", "module m"}, {"holds", "m uses x, x is class"}});
  std::vector<Finding> out;
  Vacuity(facts, resolver).check(f, out);
  EXPECT_EQ(messages(out), std::vector<std::string>{"W-RULE-NEVER-MATCHES p@m::r writes 'm uses x', and uses never leaves module (m): "
                                                    "the literal matches nothing"});
}

TEST(TestValidator, HoldsRangesClaimsAndADefinitionsCases) {
  const FakeFacts facts;
  const Resolver resolver(facts);
  const std::map<std::string, Formula> none;
  std::vector<Finding> out;
  EXPECT_FALSE(Validator(facts, resolver, none).validate(bound(facts, {{"for", "widget w in q@x"}, {"holds", "w uses w"}}), out));
  EXPECT_EQ(messages(out), (std::vector<std::string>{"E-RULE-UNKNOWN p@m::r ranges over 'widget', which is no kind of the language",
                                                     "E-RULE-UNKNOWN p@m::r ranges inside 'q@x', which nothing declares"}));
  out.clear();
  EXPECT_FALSE(Validator(facts, resolver, none).validate(bound(facts, {{"if", "a uses c; a uses b"}}, false, {"a", "b"}), out));
  EXPECT_EQ(messages(out), std::vector<std::string>{"E-RULE-UNSAFE p@m::reaches leaves its parameter 'b' unbound in one of its "
                                                    "cases: name it in a positive literal"});
  out.clear();
  Formula named = bound(facts, {{"if", "a uses b"}}, false, {"a", "b"});
  named.id = "p@m::kind";
  EXPECT_FALSE(Validator(facts, resolver, none).validate(named, out));
  EXPECT_EQ(messages(out), std::vector<std::string>{"E-RULE-RESERVED p@m::kind takes the name 'kind', which a rule reads as kind(x): "
                                                    "name it otherwise"});
  out.clear();
  EXPECT_TRUE(Validator(facts, resolver, none).validate(bound(facts, {{"for", "class c in p@m"}, {"holds", "c uses d"}}), out));
  EXPECT_TRUE(out.empty());
}

TEST(TestRules, ReadsValidatesAndChecksEveryFormulaOnce) {
  const FakeFacts facts;
  const Rules rules(facts, {{"p@m::r", true, {{"for", "class c"}, {"holds", "reaches(c, d)"}}, {}},
                            {"p@m::reaches", false, {{"if", "a uses b"}}, {"a", "b"}},
                            {"p@m::s", true, {{"for", "class c"}, {"holds", "c ="}}, {}},
                            {"p@m::t", true, {{"for", "class c"}, {"holds", "c likes d"}}, {}}});
  EXPECT_TRUE(rules.valid("p@m::r"));
  EXPECT_TRUE(rules.valid("p@m::reaches"));
  EXPECT_FALSE(rules.valid("p@m::s"));
  EXPECT_FALSE(rules.valid("p@m::t"));
  EXPECT_EQ(messages(rules.findings()),
            (std::vector<std::string>{"E-SYNTAX p@m::s does not parse: unexpected end at column 4 of its holds",
                                      "E-RULE-UNKNOWN p@m::t names the relation 'likes', which the metamodel does not declare"}));
}
