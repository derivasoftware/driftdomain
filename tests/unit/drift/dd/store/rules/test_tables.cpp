// What the rules a document writes read, as plain tables (DS-960, phase 4): TableFacts gives the words and the
// instances from Tables as the engine's model and workspace would, and TableValues makes a written value what they read.
#include <gtest/gtest.h>

#include "drift/dd/store/rules/TableFacts.hpp"
#include "drift/dd/store/rules/TableValues.hpp"

using namespace drift::dd::store::rules;
using drift::dd::store::Ojson;

namespace {
// a module holds rules (contains, inverse holder); a req is draft or approved, flaky or not, and refines a req; a
// special req derives from req
Tables tables() {
  Tables t;
  t.kinds = {{"module", -1, {}, {{"rules", 0}}},
             {"req", -1, {{"status", false, true, {"draft", "approved"}}, {"flaky", true, false, {}}}, {{"refines", 1}}},
             {"rule", -1, {{"for", false, false, {}}}, {}},
             {"special", 1, {{"status", false, true, {"draft", "approved"}}}, {{"refines", 1}}}};
  t.refs = {{"rules", "holder", true, false, {2}}, {"refines", "refined-by", false, false, {1}}};
  TableInstance m{"p@m", 0, {}, {{"rules", {3, 2}}}};
  TableInstance r1{"REQ-1", 1, {{"status", TableValues::of(Ojson("draft"))}, {"flaky", TableValues::of(Ojson(true))}}, {{"refines", {4}}}};
  TableInstance r{"p@m::r", 2, {{"for", TableValues::of(Ojson("req q"))}}, {}};
  TableInstance s{"p@m::s", 2, {}, {}};
  TableInstance r2{"REQ-2", 3, {{"tags", TableValues::of(Ojson::array({"a", 2}))}}, {}};
  t.instances = {m, r1, r, s, r2};
  return t;
}
}  // namespace

TEST(TestTableValues, MakesAWrittenValueWhatTheRulesRead) {
  EXPECT_EQ(TableValues::of(Ojson("draft")).text, "draft");
  EXPECT_TRUE(TableValues::of(Ojson("draft")).quoted);
  EXPECT_EQ(TableValues::of(Ojson(2)).text, "2");
  EXPECT_FALSE(TableValues::of(Ojson(2)).quoted);
  EXPECT_TRUE(TableValues::of(Ojson(true)).isTrue);
  EXPECT_FALSE(TableValues::of(Ojson("true")).isTrue);
  const TableValue list = TableValues::of(Ojson::array({"a", 2}));
  EXPECT_TRUE(list.list);
  EXPECT_EQ(list.members, (std::vector<std::string>{"a", "2"}));
  EXPECT_EQ(list.text, R"(["a",2])");
  EXPECT_EQ(TableValues::of(Ojson::parse(R"({"b": 1, "a": 2})")).text, R"({"b":1,"a":2})");  // its keys as written
}

TEST(TestTableFacts, GivesTheBoxAnEntityIsDeclaredInByItsAbout) {
  Tables t;
  t.kinds = {{"package", -1, {}, {}}, {"req", -1, {}, {{"about", 0}}}};
  t.refs = {{"about", "", false, true, {}}};
  t.instances = {{"shop", 0, {}, {}}, {"REQ-1", 1, {}, {{"about", {0}}}}, {"REQ-2", 1, {}, {}}};
  const TableFacts facts(t);
  EXPECT_EQ(facts.declaredIn("REQ-1"), "shop");
  EXPECT_EQ(facts.declaredIn("REQ-2"), "");  // it says none
  EXPECT_EQ(facts.parentOf("REQ-1"), "");     // about is no containment
  EXPECT_EQ(TableFacts(tables()).declaredIn("p@m::r"), "");  // no about at all
}

TEST(TestTableFacts, GivesTheWordsOfTheTables) {
  const Tables t = tables();
  const TableFacts facts(t);
  EXPECT_TRUE(facts.kind("req"));
  EXPECT_EQ(facts.kinds(), (std::vector<std::string>{"module", "req", "rule", "special"}));
  EXPECT_TRUE(facts.flag("flaky"));
  EXPECT_TRUE(facts.relation("refined-by"));
  EXPECT_TRUE(facts.relation("contains"));
  EXPECT_FALSE(facts.relation("likes"));
  EXPECT_TRUE(facts.joins("refines", "special", true));  // a derived kind has it
  EXPECT_TRUE(facts.joins("refines", "special", false));  // and stands at its end
  EXPECT_FALSE(facts.joins("refines", "module", true));
  EXPECT_TRUE(facts.joins("refined-by", "req", false));
  EXPECT_TRUE(facts.joins("contains", "rule", false));
  EXPECT_TRUE(facts.field("status").closed);
  EXPECT_EQ(facts.field("status").values, (std::set<std::string>{"draft", "approved"}));
  EXPECT_FALSE(facts.field("for").closed);
  EXPECT_FALSE(facts.field("nothing").declared);
}

TEST(TestTableFacts, GivesTheInstancesTheirRefsInTheOrderWritten) {
  const Tables t = tables();
  const TableFacts facts(t);
  EXPECT_EQ(facts.kindOf("REQ-2"), "special");
  EXPECT_EQ(facts.members("rule"), (std::vector<std::string>{"p@m::r", "p@m::s"}));
  EXPECT_EQ(facts.targets("rules", "p@m"), (std::vector<std::string>{"p@m::s", "p@m::r"}));
  EXPECT_EQ(facts.targets("contains", "p@m"), (std::vector<std::string>{"p@m::s", "p@m::r"}));
  EXPECT_EQ(facts.sources("holder", "p@m"), (std::vector<std::string>{"p@m::s", "p@m::r"}));
  EXPECT_EQ(facts.targets("refines", "REQ-1"), (std::vector<std::string>{"REQ-2"}));
  EXPECT_EQ(facts.holdersOf("rules"), (std::vector<std::string>{"p@m"}));
  EXPECT_EQ(facts.parentOf("p@m::r"), "p@m");
  EXPECT_EQ(facts.children("p@m"), (std::vector<std::string>{"p@m::s", "p@m::r"}));
  EXPECT_TRUE(facts.written("status", "draft"));
  EXPECT_TRUE(facts.written("status", "draft"));  // asked again: the values gathered the first time
  EXPECT_FALSE(facts.written("status", "approved"));
  EXPECT_FALSE(facts.written("nothing", "draft"));
  EXPECT_TRUE(facts.written("tags"));
  EXPECT_FALSE(facts.written("nothing"));
  EXPECT_EQ(facts.writtenFields(), (std::set<std::string>{"flaky", "for", "status", "tags"}));
  EXPECT_EQ(facts.fieldOf("REQ-2", "tags"), "a, 2");
  EXPECT_EQ(facts.fieldOf("p@m::r", "name"), "r");
  EXPECT_EQ(facts.propertyOf("p@m::r", "kind"), "rule");
  EXPECT_TRUE(facts.flagged("REQ-1", "flaky"));
  EXPECT_FALSE(facts.flagged("REQ-2", "flaky"));
  EXPECT_EQ(facts.count("rule"), 2u);
  EXPECT_EQ(facts.count("nothing"), 0u);
  EXPECT_EQ(facts.pairs("rules"), 2u);
  EXPECT_EQ(facts.pairs("contains"), 2u);
  EXPECT_EQ(facts.pairs("nothing"), 0u);
  EXPECT_EQ(facts.heldCount("p@m"), 2u);
  EXPECT_EQ(facts.heldCount("REQ-1"), 0u);
  EXPECT_EQ(TableFacts::parameterNames(TableValues::of(Ojson("msg: int, tag: string"))), (std::vector<std::string>{"msg", "tag"}));
  EXPECT_EQ(TableFacts::entityName("shop@store"), "store");
  EXPECT_EQ(TableFacts::shortName("logic.rule"), "rule");
}
