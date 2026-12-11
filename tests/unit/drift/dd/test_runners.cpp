// Rules, domain checks and the engine as a whole over a loaded workspace (DS-598).
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/CheckRunner.hpp"
#include "drift/dd/Engine.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/RuleRunner.hpp"

using namespace drift::dd;

class TestRuleRunner : public ::testing::Test {
 protected:
  static constexpr const char* kRule = R"(, "traits": [{"name": "numbered", "attributes": [{"name": "k", "type": "int", "optional": true}],
  "rules": [{"name": "positive", "severity": "warning", "expr": {"op": ">", "l": {"path": ["k"]}, "r": {"lit": 0}}}]}])";

  static std::string messages(LoadedDomain& loaded) {
    loaded.findings->clear();
    RuleRunner(loaded.workspace, *loaded.findings, loaded.inProgress).run();
    std::string out;
    for (const Reported& r : loaded.findings->sorted()) out += r.finding.code + ": " + r.finding.message + "\n";
    return out;
  }
};

TEST_F(TestRuleRunner, ReportsARuleThatDoesNotHoldAndSkipsOneThatReadsAnAbsent) {
  std::string ir = LoadedDomain::ir(kRule);
  ir.replace(ir.find(R"("name_pattern")"), 14, R"("traits": ["numbered"], "name_pattern")");
  LoadedDomain loaded(ir, R"({"ir": "dd-ir/0", "instances": [
    {"kind": "d:req", "name": "R1", "attributes": {"status": "draft", "k": 0}},
    {"kind": "d:req", "name": "R2", "attributes": {"status": "draft"}}]})");
  EXPECT_EQ(messages(loaded), "W-NUMBERED-POSITIVE: R1 breaks positive\n");
}

class TestCheckRunner : public TestRuleRunner {
 protected:
  static std::string run(LoadedDomain& loaded) {
    loaded.findings->clear();
    CheckRunner(loaded.workspace, *loaded.findings, loaded.inProgress).run();
    std::string out;
    for (const Reported& r : loaded.findings->sorted()) out += r.finding.subject + ": " + r.finding.message + "\n";
    return out;
  }
};

TEST_F(TestCheckRunner, ReportsEachBindingThatBreaksTheAssertion) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "checks": [{"code": "W-ORPHAN", "severity": "warning", "message": "{r} has no parent",
    "for": [{"var": "r", "entity": "req"}], "where": {"op": "==", "l": {"path": ["r", "status"]}, "r": {"enum": "draft"}},
    "assert": {"mode": "always", "expr": {"op": "not", "e": {"call": "empty", "args": [{"path": ["r", "parent"]}]}}}}])"));
  EXPECT_EQ(run(loaded), "d:R2: R2 has no parent\n");
}

TEST_F(TestCheckRunner, ReportsAtTheRefsOwnerAndWithNoBindingAsFree) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "checks": [
    {"code": "W-AT", "severity": "warning", "message": "{c} under {p}", "for": [{"var": "c", "entity": "req"}, {"var": "p", "in": {"path": ["c", "parent"]}}],
     "subject": {"path": ["c", "parent"]}},
    {"code": "W-FREE", "severity": "warning", "message": "once", "for": []}])"));
  EXPECT_EQ(run(loaded), "d:R3: R3 under R2\n: once\nd:R1: R1 under R2\n");  // no place first, then by code
}

/// DS-1083: a finding holds the other instances its binding bound, by key, in the order of the variables; not its
/// subject, and nothing for a check with no binding.
TEST_F(TestCheckRunner, GivesEachFindingTheOtherInstancesItsBindingBound) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "checks": [
    {"code": "W-AT", "severity": "warning", "message": "{c} under {p}", "for": [{"var": "c", "entity": "req"}, {"var": "p", "in": {"path": ["c", "parent"]}}],
     "subject": {"path": ["c", "parent"]}},
    {"code": "W-FREE", "severity": "warning", "message": "once", "for": []}])"));
  run(loaded);
  std::string out;
  for (const Reported& r : loaded.findings->sorted()) {
    out += r.finding.code + " " + r.finding.subject + ":";
    for (const std::string& key : r.bound) out += " " + key;
    out += "\n";
  }
  EXPECT_EQ(out, "W-AT d:R3: d:R2\nW-FREE :\nW-AT d:R1: d:R2\n");
}

TEST(TestEngine, RunsTheFreeChecksTheRulesAndTheChecksIntoTheWrittenFindings) {
  Engine engine;
  engine.loadIr(Json::parse(LoadedDomain::ir()));
  engine.loadInstances(Json::parse(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "x", "attributes": {"status": "draft"}}]})"));
  const std::vector<Reported> findings = engine.run();
  ASSERT_EQ(findings.size(), 1u);
  EXPECT_EQ(findings[0].finding.code, "E-NAME-PATTERN");
  EXPECT_EQ(engine.run().size(), 1u);  // a second run starts afresh
  EXPECT_NE(engine.written(findings).find("\"x does not match ^R\""), std::string::npos);
}

TEST(TestEngine, GivesTheWorkspaceItRanAndEachFindingsSeverityByName) {  // what FactsOf reads (DS-1044)
  Engine engine;
  engine.loadIr(Json::parse(LoadedDomain::ir()));
  engine.loadInstances(Json::parse(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "x", "attributes": {"status": "draft"}}]})"));
  const std::vector<Reported> findings = engine.run();
  ASSERT_EQ(engine.workspace().count(), 1);
  EXPECT_EQ(engine.workspace().instance(0).qualified, "d:x");
  ASSERT_EQ(findings.size(), 1u);
  EXPECT_EQ(engine.severityName(findings[0]), "error");
}

TEST(TestEngine, RefusesInstancesOrARunBeforeADomainDocument) {
  Engine engine;
  EXPECT_THROW(engine.loadInstances(Json::parse(R"({"ir": "dd-ir/0", "instances": []})")), LoadError);
  EXPECT_THROW(engine.run(), LoadError);
}
