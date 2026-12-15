// Expressions evaluated over a loaded workspace (DS-598).
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/Absent.hpp"
#include "drift/dd/Calls.hpp"
#include "drift/dd/Comparison.hpp"
#include "drift/dd/Template.hpp"

using namespace drift::dd;

TEST(TestEvaluator, ReadsAnInstancesMembersInARule) {
  LoadedDomain loaded;
  const int r1 = loaded.id("R1");
  EXPECT_EQ(loaded.eval(R"({"path": ["status"]})", r1).form, Value::Form::Enum);
  EXPECT_EQ(loaded.eval(R"({"path": ["n"]})", r1).number, 2);
  EXPECT_EQ(loaded.eval(R"({"path": ["parent"]})", r1).set, (std::vector<int>{loaded.id("R2")}));
  EXPECT_THROW(loaded.eval(R"({"path": ["n"]})", loaded.id("R2")), Absent);
}

TEST(TestEvaluator, QuantifiesOverAKindAndOverACollection) {
  LoadedDomain loaded;
  EXPECT_TRUE(loaded.eval(R"({"quant": "any", "var": "r", "_kind": 0, "where": {"op": "==", "l": {"path": ["r", "status"]}, "r": {"enum": "approved"}}})").truth);
  EXPECT_FALSE(loaded.eval(R"({"quant": "all", "var": "r", "_kind": 0, "where": {"op": "==", "l": {"path": ["r", "status"]}, "r": {"enum": "approved"}}})").truth);
  EXPECT_TRUE(loaded.eval(R"({"quant": "any", "var": "t", "in": {"path": ["tags"]}, "where": {"op": "==", "l": {"path": ["t"]}, "r": {"lit": "b"}}})",
                          loaded.id("R1"))
                  .truth);
}

TEST(TestEvaluator, FindsTheFirstMemberThatPassesInTheCollectionsOrder) {
  LoadedDomain loaded;
  const int r1 = loaded.id("R1");  // tags a, b
  EXPECT_EQ(loaded.eval(R"({"quant": "first", "var": "t", "in": {"path": ["tags"]}, "where": {"op": "!=", "l": {"path": ["t"]}, "r": {"lit": "z"}}})", r1).text, "a");
  EXPECT_EQ(loaded.eval(R"({"quant": "first", "var": "t", "in": {"path": ["tags"]}, "where": {"op": "==", "l": {"path": ["t"]}, "r": {"lit": "b"}}})", r1).text, "b");
  EXPECT_THROW(loaded.eval(R"({"quant": "first", "var": "t", "in": {"path": ["tags"]}, "where": {"op": "==", "l": {"path": ["t"]}, "r": {"lit": "z"}}})", r1), Absent);
}

TEST(TestEvaluator, CountsTheMembersThatPassAndNotOneWhoseWhereReadsAnAbsent) {
  LoadedDomain loaded;
  const int r1 = loaded.id("R1");  // tags a, b
  EXPECT_EQ(loaded.eval(R"({"quant": "count", "var": "t", "in": {"path": ["tags"]}, "where": {"op": "!=", "l": {"path": ["t"]}, "r": {"lit": "a"}}})", r1).raw, 1);
  EXPECT_EQ(loaded.eval(R"({"quant": "count", "var": "t", "in": {"path": ["tags"]}, "where": {"op": "==", "l": {"path": ["t"]}, "r": {"lit": "z"}}})", r1).raw, 0);
  // a record that does not write the field: its where reads an absent, so it does not pass
  const std::string params = R"({"lit": [{"name": "a"}, {"name": "b", "default": "0"}, {"name": "c", "default": "1"}]})";
  EXPECT_EQ(loaded.eval(R"({"quant": "count", "var": "p", "in": )" + params + R"(, "where": {"op": "==", "l": {"path": ["p", "default"]}, "r": {"lit": "0"}}})").raw, 1);
}

TEST(TestEvaluator, SaysARecordsFieldIsWrittenWhenTheRecordHoldsIt) {
  LoadedDomain loaded;
  const std::string params = R"({"lit": [{"name": "a", "type": "int"}, {"name": "b", "type": "int", "default": "0"}]})";
  const std::string required =
      R"({"quant": "count", "var": "p", "in": )" + params + R"(, "where": {"op": "not", "e": {"call": "written", "args": [{"path": ["p", "default"]}]}}})";
  EXPECT_EQ(loaded.eval(required).raw, 1);
  EXPECT_EQ(loaded.eval(R"({"quant": "count", "var": "p", "in": )" + params + R"(, "where": {"call": "written", "args": [{"path": ["p", "type"]}]}})").raw, 2);
}

TEST(TestEvaluator, EvaluatesBothSidesSoAnAbsentAnywhereSkips) {
  LoadedDomain loaded;
  EXPECT_THROW(loaded.eval(R"({"op": "or", "l": {"lit": true}, "r": {"path": ["n"]}})", loaded.id("R2")), Absent);
  EXPECT_TRUE(loaded.eval(R"({"op": "in", "l": {"lit": "a"}, "r": {"path": ["tags"]}})", loaded.id("R1")).truth);
}

TEST(TestEvaluator, RangesAnElementBindingOverARefsWrittenTargets) {
  LoadedDomain loaded(LoadedDomain::ir(), R"({"ir": "dd-ir/0", "instances": [
    {"kind": "d:req", "name": "R1", "attributes": {"status": "draft"}, "refs": {"parent": ["R9"]}}]})");
  Evaluator ev = loaded.evaluator();
  ev.vars.emplace_back("r", 0);
  const std::vector<Value> targets = ev.elements(Json::parse(R"({"path": ["r", "parent"]})"));
  ASSERT_EQ(targets.size(), 1u);
  EXPECT_EQ(targets[0].form, Value::Form::Text);  // open: its text
  EXPECT_EQ(ev.text(Value::ofSet({0}), 0), "R1");
}

TEST(TestComparison, ComparesAnEnumValueByItsPlace) {
  LoadedDomain loaded;
  Value approved = loaded.eval(R"({"path": ["status"]})", loaded.id("R1"));
  const Comparison compare(loaded.model);
  EXPECT_TRUE(compare.compare(">", approved, Value::ofText("draft")));
  EXPECT_EQ(compare.order(approved, Value::ofText("frozen")), 2);
}

TEST(TestComparison, ComparesEntitiesAndSetsByIdentityAndMembership) {
  LoadedDomain loaded;
  const Comparison compare(loaded.model);
  EXPECT_TRUE(compare.compare("==", Value::ofSet({1, 2}), Value::ofEntity(2)));
  EXPECT_TRUE(compare.compare("!=", Value::ofEntity(1), Value::ofEntity(2)));
  EXPECT_FALSE(compare.compare("<", Value::ofText("a"), Value::ofNumber(1, 1)));
  EXPECT_TRUE(Comparison::memberOf(Value::ofSet({1, 3}), Value::ofEntity(3)));
}

TEST(TestCalls, EvaluatesTheEnginesCalls) {
  LoadedDomain loaded;
  const int r1 = loaded.id("R1");
  EXPECT_EQ(loaded.eval(R"({"call": "count", "args": [{"path": ["tags"]}]})", r1).number, 2);
  EXPECT_TRUE(loaded.eval(R"({"call": "matches", "args": [{"path": ["name"]}, {"lit": "^R\\d$"}]})", r1).truth);
  EXPECT_TRUE(loaded.eval(R"({"call": "written", "args": [{"path": ["parent"]}]})", r1).truth);
  EXPECT_FALSE(loaded.eval(R"({"call": "written", "args": [{"path": ["tags"]}]})", loaded.id("R2")).truth);
  EXPECT_EQ(loaded.eval(R"({"call": "join", "args": [{"path": ["tags"]}, {"lit": "+"}]})", r1).text, "a+b");
  EXPECT_TRUE(loaded.eval(R"({"call": "no-cycle", "args": [{"path": ["parent"]}]})", r1).truth);
}

TEST(TestCalls, SplitsATextKeepsEachPartOnceAndTakesTheFirst) {
  LoadedDomain loaded;
  const Value parts = loaded.eval(R"({"call": "split", "args": [{"lit": " python, cpp ,, python"}, {"lit": ","}]})");
  EXPECT_EQ(parts.raw, Json::parse(R"(["python", "cpp", "python"])"));
  const std::string once = R"({"call": "unique", "args": [{"call": "split", "args": [{"lit": "python, cpp, python"}, {"lit": ","}]}]})";
  EXPECT_EQ(loaded.eval(once).raw, Json::parse(R"(["cpp", "python"])"));
  EXPECT_EQ(loaded.eval(R"({"call": "first", "args": [)" + once + "]}").text, "cpp");
  EXPECT_EQ(loaded.eval(R"({"call": "rest", "args": [)" + once + "]}").raw, Json::parse(R"(["python"])"));
  EXPECT_THROW(loaded.eval(R"({"call": "first", "args": [{"lit": []}]})"), Absent);
}

TEST(TestCalls, ChoosesOneSideAndNeverEvaluatesTheOther) {
  LoadedDomain loaded;
  const int r2 = loaded.id("R2");  // no n: reading it is absent
  EXPECT_EQ(loaded.eval(R"({"call": "if", "args": [{"lit": true}, {"lit": "x"}, {"path": ["n"]}]})", r2).text, "x");
  EXPECT_EQ(loaded.eval(R"({"call": "if", "args": [{"lit": false}, {"path": ["n"]}, {"lit": "y"}]})", r2).text, "y");
  EXPECT_THROW(loaded.eval(R"({"call": "if", "args": [{"lit": false}, {"lit": "x"}, {"path": ["n"]}]})", r2), Absent);
}

TEST(TestCalls, ReadsTheFolderOfAnInstancesFile) {
  LoadedDomain loaded;
  Evaluator ev = loaded.evaluator();
  ev.vars.emplace_back("r", loaded.id("R1"));
  EXPECT_EQ(Calls(ev).call(Json::parse(R"({"call": "folder", "args": [{"path": ["r"]}]})")).text, "y");
  ev.vars[0].second = loaded.id("R2");
  EXPECT_THROW(Calls(ev).call(Json::parse(R"({"call": "folder", "args": [{"path": ["r"]}]})")), Absent);
}

TEST(TestCalls, ReadsANumberlessRevisionAsAbsent) {
  LoadedDomain loaded;
  EXPECT_EQ(loaded.eval(R"({"call": "base", "args": [{"lit": "REQ-00001-2"}]})").text, "REQ-00001");
  EXPECT_EQ(loaded.eval(R"({"call": "revision", "args": [{"lit": "REQ-00001-2"}]})").number, 2);
  EXPECT_THROW(loaded.eval(R"({"call": "revision", "args": [{"lit": "REQ"}]})"), Absent);
}

TEST(TestCalls, ReadsACallBackIntoAPredicateAsFalse) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "predicates": [{"name": "loop", "params": [{"var": "r", "entity": "req"}],
    "expr": {"call": "loop", "args": [{"path": ["r"]}]}}])"));
  Evaluator ev = loaded.evaluator();
  ev.vars.emplace_back("x", loaded.id("R1"));
  EXPECT_FALSE(Calls(ev).call(Json::parse(R"({"call": "loop", "args": [{"path": ["x"]}]})")).truth);
  EXPECT_TRUE(loaded.inProgress.empty());
}

TEST(TestTemplate, FillsEachPlaceholderFromTheBindings) {
  LoadedDomain loaded;
  Evaluator ev = loaded.evaluator();
  ev.self = loaded.id("R1");
  ev.vars.emplace_back("r", loaded.id("R2"));
  EXPECT_EQ(Template(ev).fill("{name} {r} {r.status} {status} {parent} {n}", 0, ev.self), "R1 R2 draft approved R2 2");
}

TEST(TestTemplate, KeepsWhatNothingNamesAndReadsAnAbsentAsNothing) {
  LoadedDomain loaded;
  Evaluator ev = loaded.evaluator();
  ev.self = loaded.id("R2");
  EXPECT_EQ(Template(ev).fill("{{x}} [{n}] {none}", 0, ev.self), "{x} [] {none}");
  EXPECT_EQ(Template::plain("a}}b"), "a}b");
}

// A check has no instance of its own (self -1): a name no variable binds is absent, for a path and for every call
// that locates its argument, instead of reading instance -1 (DS-987).
TEST(TestEvaluator, ReadsANameNoVariableBindsAsAbsentInACheck) {
  LoadedDomain loaded;
  EXPECT_THROW(loaded.eval(R"({"path": ["n"]})"), Absent);
  for (const char* call : {"written", "changed", "targets", "no-cycle", "reachable"})
    EXPECT_THROW(loaded.eval(std::string(R"({"call": ")") + call + R"(", "args": [{"path": ["parent"]}]})"), Absent) << call;
}

// outside(x.a) (DS-1109): the values an attribute typed an enum, or a set of one, holds that its enum does not, in the
// order written, one written twice twice as ds's checkFields says it; nothing when the attribute is unwritten, empty, or every value it holds is the enum's. The
// attribute is still refused with E-ATTR-TYPE, an empty text too, and reads as absent, as before.
class TestOutside : public ::testing::Test {
 protected:
  static std::string domain() {
    return R"({"ir": "dd-ir/0", "domains": [{"name": "d",
      "enums": [{"name": "status", "values": ["draft", "approved"]}],
      "entities": [{"name": "req", "parent": "static",
        "attributes": [{"name": "status", "type": {"enum": "status"}, "optional": true},
                       {"name": "marks", "type": "set<status>", "optional": true}]}]}]})";
  }
  static std::string instances() {
    return R"({"ir": "dd-ir/0", "instances": [
      {"kind": "d:req", "name": "Stray", "attributes": {"status": "aproved", "marks": ["draft", "gone", "lost", "gone"]}},
      {"kind": "d:req", "name": "Held", "attributes": {"status": "draft", "marks": ["approved"]}},
      {"kind": "d:req", "name": "Empty", "attributes": {"status": "", "marks": []}},
      {"kind": "d:req", "name": "Unwritten"}]})";
  }
};

TEST_F(TestOutside, GivesEachValueTheEnumDoesNotHoldInTheOrderWritten) {
  LoadedDomain loaded(domain(), instances());
  const int stray = loaded.id("Stray");
  EXPECT_EQ(loaded.eval(R"({"call": "outside", "args": [{"path": ["status"]}]})", stray).raw, Json::parse(R"(["aproved"])"));
  EXPECT_EQ(loaded.eval(R"({"call": "outside", "args": [{"path": ["marks"]}]})", stray).raw, Json::parse(R"(["gone", "lost"])"));  // gone once (DS-1163)
}

TEST_F(TestOutside, GivesNothingForAValueHeldAnEmptyOneOrOneUnwritten) {
  LoadedDomain loaded(domain(), instances());
  for (const char* name : {"Held", "Empty", "Unwritten"})
    for (const char* attribute : {"status", "marks"})
      EXPECT_EQ(loaded.eval(std::string(R"({"call": "outside", "args": [{"path": [")") + attribute + R"("]}]})", loaded.id(name)).raw,
                Json::array())
          << name << "." << attribute;
}

TEST_F(TestOutside, LeavesTheValueRefusedAndAbsentAsBefore) {
  LoadedDomain loaded(domain(), instances());
  std::string refused;
  for (const Reported& r : loaded.findings->sorted())
    if (r.finding.code == "E-ATTR-TYPE") refused += r.finding.message + "; ";
  EXPECT_EQ(refused, "Empty.status is not a status; Stray.marks is not a set<status>; Stray.status is not a status; ") << refused;
  EXPECT_THROW(loaded.eval(R"({"path": ["status"]})", loaded.id("Stray")), Absent);
}
