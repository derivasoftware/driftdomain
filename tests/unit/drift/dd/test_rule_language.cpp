// The rules a document writes, read by the engine (DS-960): RuleTables fills from the model and the workspace what
// store::rules::TableFacts reads, the domain's words and the instances;
// RuleLanguage reads every instance of a kind whose attributes are clauses and reports what the rule language finds.
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/RuleTables.hpp"
#include "drift/dd/store/rules/TableFacts.hpp"
#include "drift/dd/store/rules/TableValues.hpp"
#include "drift/dd/RuleLanguage.hpp"

using namespace drift::dd;
using drift::dd::store::rules::TableFacts;
using drift::dd::store::rules::Tables;
using drift::dd::store::rules::TableValues;

namespace {
// d: a module holds rules and defs (contains); a req is approved or draft, is flaky or not, and refines a req
std::string domain() {
  return R"({"ir": "dd-ir/0", "domains": [{"name": "d",
    "enums": [{"name": "status", "values": ["draft", "approved"]}],
    "entities": [
      {"name": "m.module", "parent": "static",
       "refs": [{"name": "rules", "target": "m.rule", "min": 0, "max": null, "base": "contains", "inverse": "holder"},
                {"name": "defs", "target": "m.def", "min": 0, "max": null, "base": "contains"}]},
      {"name": "m.req", "parent": "static",
       "attributes": [{"name": "status", "type": {"enum": "status"}, "optional": true},
                      {"name": "flaky", "type": "bool", "optional": true}],
       "refs": [{"name": "refines", "target": "m.req", "min": 0, "max": null, "base": "about", "inverse": "refined-by"}]},
      {"name": "m.rule", "parent": "static",
       "attributes": [{"name": "for", "type": "text", "optional": true, "source": "syntax", "clause": "for"},
                      {"name": "holds", "type": "text", "optional": true, "source": "syntax", "clause": "holds"}]},
      {"name": "m.def", "parent": "static",
       "attributes": [{"name": "parameters", "type": "list<text>", "default": [], "source": "syntax", "clause": "parameters"},
                      {"name": "if", "type": "text", "optional": true, "source": "syntax", "clause": "if"}]}]}]})";
}
std::string instances() {
  return R"json({"ir": "dd-ir/0", "instances": [
    {"kind": "d:m.module", "name": "p@m", "refs": {"rules": ["d:p@m::r", "d:p@m::s"], "defs": ["d:p@m::reaches"]}},
    {"kind": "d:m.req", "name": "REQ-00001-1", "attributes": {"status": "draft", "flaky": true}},
    {"kind": "d:m.rule", "name": "p@m::r", "attributes": {"for": "req q", "holds": "q refines x, reaches(q, x)"}},
    {"kind": "d:m.rule", "name": "p@m::s", "attributes": {"for": "req q", "holds": "q likes x, reaches(q)"}},
    {"kind": "d:m.def", "name": "p@m::reaches", "attributes": {"parameters": ["a", "b"], "if": "a refines b"}}]})json";
}
}  // namespace

TEST(TestRuleTables, GivesTheDomainsWordsAndTheInstances) {
  LoadedDomain loaded(domain(), instances());
  const Tables tables = RuleTables::of(loaded.workspace);
  const TableFacts facts(tables);
  EXPECT_TRUE(facts.kind("req"));
  EXPECT_FALSE(facts.kind("m.req"));
  EXPECT_TRUE(facts.flag("flaky"));
  EXPECT_TRUE(facts.relation("refines"));
  EXPECT_TRUE(facts.relation("refined-by"));
  EXPECT_TRUE(facts.relation("contains"));
  EXPECT_FALSE(facts.relation("likes"));
  EXPECT_TRUE(facts.joins("refines", "req", true));
  EXPECT_FALSE(facts.joins("refines", "module", true));
  EXPECT_TRUE(facts.joins("refined-by", "req", false));
  EXPECT_TRUE(facts.joins("contains", "rule", false));
  EXPECT_FALSE(facts.joins("contains", "req", false));
  const auto status = facts.field("status");
  EXPECT_TRUE(status.declared);
  EXPECT_TRUE(status.closed);
  EXPECT_EQ(status.values, (std::set<std::string>{"draft", "approved"}));
  EXPECT_FALSE(facts.field("nothing").declared);
  EXPECT_TRUE(facts.declared("p@m::r"));
  EXPECT_EQ(facts.kindOf("REQ-00001-1"), "req");
  EXPECT_EQ(facts.kindOf("nothing"), "");
  EXPECT_TRUE(facts.written("flaky", "true"));
  EXPECT_TRUE(facts.written("status", "draft"));
  EXPECT_FALSE(facts.written("status", "approved"));
  EXPECT_EQ(TableFacts::shortName("m.req"), "req");
}

TEST(TestRuleTables, GivesWhatARuleIsEvaluatedOverInTheOrderWritten) {
  LoadedDomain loaded(domain(), instances());
  const Tables tables = RuleTables::of(loaded.workspace);
  const TableFacts facts(tables);
  EXPECT_EQ(facts.members("rule"), (std::vector<std::string>{"p@m::r", "p@m::s"}));
  EXPECT_EQ(facts.targets("rules", "p@m"), (std::vector<std::string>{"p@m::r", "p@m::s"}));
  EXPECT_EQ(facts.targets("contains", "p@m"), (std::vector<std::string>{"p@m::r", "p@m::s", "p@m::reaches"}));
  EXPECT_EQ(facts.sources("holder", "p@m"), (std::vector<std::string>{"p@m::r", "p@m::s"}));
  EXPECT_EQ(facts.holdersOf("rules"), (std::vector<std::string>{"p@m"}));
  EXPECT_EQ(facts.parentOf("p@m::reaches"), "p@m");
  EXPECT_EQ(facts.parentOf("p@m"), "");
  EXPECT_EQ(facts.children("p@m").size(), 3u);
  EXPECT_EQ(facts.fieldOf("p@m::reaches", "parameters"), "a, b");
  EXPECT_EQ(facts.fieldOf("REQ-00001-1", "status"), "draft");
  EXPECT_EQ(facts.fieldOf("REQ-00001-1", "absent"), "");
  EXPECT_EQ(facts.fieldOf("p@m::r", "name"), "r");
  EXPECT_EQ(facts.propertyOf("p@m::r", "kind"), "rule");
  EXPECT_EQ(facts.propertyOf("p@m::r", "id"), "p@m::r");
  EXPECT_EQ(facts.propertyOf("nothing", "id"), "");
  EXPECT_TRUE(facts.flagged("REQ-00001-1", "flaky"));
  EXPECT_FALSE(facts.flagged("p@m::r", "flaky"));
  EXPECT_EQ(TableFacts::entityName("shop@store::Cart"), "Cart");
  EXPECT_EQ(TableFacts::entityName("shop@store"), "store");
  EXPECT_EQ(TableFacts::entityName("shop"), "shop");
  EXPECT_EQ(TableFacts::parameterNames(TableValues::of(Json("msg: int, tag: string"))), (std::vector<std::string>{"msg", "tag"}));
  EXPECT_EQ(TableFacts::parameterNames(TableValues::of(Json::array({"msg: int", " n"}))), (std::vector<std::string>{"msg", "n"}));
  EXPECT_TRUE(TableFacts::parameterNames(TableValues::of(Json())).empty());
  EXPECT_TRUE(TableFacts::parameterNames(TableValues::of(Json(2))).empty());
  EXPECT_EQ(TableValues::of(Json::object({{"b", 1}, {"a", 2}})).text, R"({"b":1,"a":2})");  // as written
  EXPECT_TRUE(facts.argsTo("p@m::r").empty());  // it calls nothing
}

TEST(TestRuleLanguage, ReportsWhatTheRuleLanguageFindsAboutEachRule) {
  LoadedDomain loaded(domain(), instances());
  RuleLanguage(loaded.workspace, *loaded.findings).run();
  std::vector<std::string> said;
  for (const Reported& r : loaded.findings->sorted())
    if (r.finding.code.rfind("E-RULE", 0) == 0) said.push_back(r.finding.code + " " + r.finding.subject + " " + r.finding.message);
  EXPECT_EQ(said, (std::vector<std::string>{
                      "E-RULE-ARITY d:p@m::s p@m::s applies p@m::reaches to 1 arguments; it takes 2",
                      "E-RULE-BROKEN d:p@m::r p@m::r is broken for q = REQ-00001-1",
                      "E-RULE-UNKNOWN d:p@m::s p@m::s names the relation 'likes', which the metamodel does not declare"}));
}
