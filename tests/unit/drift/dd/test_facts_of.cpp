// FactsOf (DS-1044): a run's facts in driftcore's FactBase, over FactsDomain's small domain.
#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "FactsDomain.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/FactsOf.hpp"
#include "drift/dd/LoadError.hpp"

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;
using drift::dd::AttributeDecl;
using drift::dd::Engine;
using drift::dd::FactsOf;
using drift::dd::Json;

namespace {

std::vector<std::string> targets(const FactBase& facts, std::string_view relation, std::string_view from) {
  std::vector<std::string> out;
  for (const std::uint32_t row : facts.outgoing(facts.relationKindNamed(relation), from)) out.emplace_back(facts.to(row));
  return out;
}

}  // namespace

TEST(TestFactsOf, DeclaresEachKindWithItsPerspectiveAndKeyedChildren) {
  Engine engine;
  const auto found = FactsDomain::run(engine);
  const FactBase facts = FactsOf::of(engine, found, "");
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("d:box")), Perspective::Static);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("d:step")), Perspective::Dynamic);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("d:rule")), Perspective::Logic);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("d:chart")), Perspective::View);
  EXPECT_EQ(facts.childrenOf(facts.kindNamed("d:box")), Containment::Keyed);
  EXPECT_EQ(facts.kindName(facts.kindOf(facts.entityOf("d:D"))), "d:widget");  // as written: no domain declares it
}

TEST(TestFactsOf, ClassesEachFieldAndKeepsOneItsKindDoesNotDeclare) {
  Engine engine;
  const auto found = FactsDomain::run(engine);
  const FactBase facts = FactsOf::of(engine, found, "");
  EXPECT_EQ(facts.classOf(facts.fieldNamed("d:box", "note")), FieldClass::Prose);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("d:box", "size")), FieldClass::Derived);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("d:box", "colour")), FieldClass::Semantic);
  EXPECT_EQ(facts.valueOf(facts.entityOf("d:B"), "colour"), std::optional<std::string_view>("red"));
  EXPECT_EQ(facts.valueOf(facts.entityOf("d:C"), "size"), std::optional<std::string_view>("3"));
  EXPECT_FALSE(facts.valueOf(facts.entityOf("d:C"), "note").has_value());  // written null: no value
}

TEST(TestFactsOf, PutsEachInstanceInItsHolderAndASecondHoldingAmongTheRelations) {
  Engine engine;
  const auto found = FactsDomain::run(engine);
  const FactBase facts = FactsOf::of(engine, found, "");
  EXPECT_EQ(facts.parentKey(facts.entityOf("d:A")), "");
  EXPECT_EQ(facts.parentKey(facts.entityOf("d:B")), "d:A");
  const std::string holder(facts.parentKey(facts.entityOf("d:C")));
  const std::string other = holder == "d:A" ? "d:B" : "d:A";
  EXPECT_EQ(targets(facts, "holds", other), std::vector<std::string>{"d:C"});
  EXPECT_TRUE(targets(facts, "holds", holder).empty());
  EXPECT_EQ(targets(facts, "uses", "d:A"), (std::vector<std::string>{"d:B", "d:C"}));
}

TEST(TestFactsOf, HoldsANameWrittenTwiceAsTheOneInstanceItsWritingsMake) {
  Engine engine;
  const auto found = FactsDomain::run(engine);
  const FactBase facts = FactsOf::of(engine, found, "");
  const drift::dd::Instance& e = engine.workspace().instance(engine.workspace().idOf("d:E"));
  EXPECT_EQ(facts.valueOf(facts.entityOf("d:E"), "note"), std::optional<std::string_view>(FactsOf::text(e.attributes["note"])));
  EXPECT_EQ(targets(facts, "uses", "d:E"), std::vector<std::string>{"d:A"});
}

TEST(TestFactsOf, BindsEachFindingsSubjectAndNamesTheFrame) {
  Engine engine;
  const auto found = FactsDomain::run(engine);
  ASSERT_FALSE(found.empty());  // D's kind is declared nowhere
  const FactBase facts = FactsOf::of(engine, found, "abc123");
  ASSERT_EQ(facts.findings(), found.size());
  for (std::uint32_t f = 0; f < facts.findings(); ++f) {
    EXPECT_EQ(facts.code(f), found[f].finding.code);
    EXPECT_EQ(facts.severity(f), engine.severityName(found[f]));
    if (!facts.subject(f).empty()) EXPECT_EQ(facts.boundKeys(f), std::vector<std::string_view>{facts.subject(f)});
  }
  EXPECT_EQ(facts.frame().tool, "driftdomain");
  EXPECT_FALSE(facts.frame().engine.empty());
  EXPECT_EQ(facts.frame().revision, "abc123");
  EXPECT_EQ(facts.frame().roots, std::vector<std::string>{"d"});
  EXPECT_TRUE(facts.sealed());
}

TEST(TestFactsOf, NamesNoLineageWhenNoKindsNamesCarryARevision) {
  Engine engine;
  FactsDomain::run(engine);
  EXPECT_TRUE(FactsOf::lineage(engine).empty());
}

TEST(TestFactsOf, TakesAPerspectiveFromEachCoreBase) {
  EXPECT_EQ(FactsOf::perspective("static"), Perspective::Static);
  EXPECT_EQ(FactsOf::perspective("dynamic"), Perspective::Dynamic);
  EXPECT_EQ(FactsOf::perspective("logic"), Perspective::Logic);
  EXPECT_EQ(FactsOf::perspective("finding"), Perspective::Logic);
  EXPECT_EQ(FactsOf::perspective("view"), Perspective::View);
}

TEST(TestFactsOf, ClassesAnAttributeByWhoSetsItAndItsType) {
  AttributeDecl a;
  a.type.primitive = "text";
  EXPECT_EQ(FactsOf::fieldClass(a), FieldClass::Prose);
  a.source = "derived";
  EXPECT_EQ(FactsOf::fieldClass(a), FieldClass::Derived);
  a.source = "syntax";
  a.type.primitive = "int";
  EXPECT_EQ(FactsOf::fieldClass(a), FieldClass::Semantic);
}

TEST(TestFactsOf, WritesAStringAsItIsAndAnyOtherValueAsJson) {
  EXPECT_EQ(FactsOf::text(Json("plain")), "plain");
  EXPECT_EQ(FactsOf::text(Json(3)), "3");
  EXPECT_EQ(FactsOf::text(Json::array({"a", "b"})), R"(["a","b"])");
}

TEST(TestFactsOf, KnowsAKindsChildrenByPlaceOnlyWhenEveryRefHoldingThemIsOrdered) {
  Engine engine;
  engine.loadIr(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
    {"name": "seq", "parent": "dynamic", "refs": [
      {"name": "steps", "target": "seq", "min": 0, "max": null, "base": "contains", "ordered": true}]},
    {"name": "mixed", "parent": "static", "refs": [
      {"name": "steps", "target": "seq", "min": 0, "max": null, "base": "contains", "ordered": true},
      {"name": "parts", "target": "seq", "min": 0, "max": null, "base": "contains"}]},
    {"name": "leaf", "parent": "static"}]}]})"));
  engine.loadInstances(Json::parse(R"({"ir": "dd-ir/0", "instances": []})"));
  const auto found = engine.run();
  const FactBase facts = FactsOf::of(engine, found, "");
  EXPECT_EQ(facts.childrenOf(facts.kindNamed("d:seq")), Containment::Ordered);
  EXPECT_EQ(facts.childrenOf(facts.kindNamed("d:mixed")), Containment::Keyed);  // one keyed holding: known by name
  EXPECT_EQ(facts.childrenOf(facts.kindNamed("d:leaf")), Containment::Keyed);
}

TEST(TestFactsOf, RefusesAnOrderedRefThatDoesNotContain) {  // the loader refuses it, as the generator does (DS-1044)
  Engine engine;
  EXPECT_THROW(engine.loadIr(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
    {"name": "seq", "parent": "dynamic", "refs": [
      {"name": "next", "target": "seq", "min": 0, "max": null, "base": "about", "ordered": true}]}]}]})")),
               drift::dd::LoadError);
}

/// A ref the domain marks derived is a derived relation kind; one not marked is written (DS-1084).
TEST(TestFactsOf, GivesARefMarkedDerivedADerivedRelationKind) {
  Engine engine;
  engine.loadIr(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
    {"name": "seq", "parent": "dynamic", "refs": [
      {"name": "via", "target": "seq", "min": 0, "max": null, "base": "depends", "derived": true},
      {"name": "next", "target": "seq", "min": 0, "max": null, "base": "about"}]}]}]})"));
  engine.loadInstances(Json::parse(R"({"ir": "dd-ir/0", "instances": []})"));
  const auto found = engine.run();
  const FactBase facts = FactsOf::of(engine, found, "");
  EXPECT_TRUE(facts.derived(facts.relationKindNamed("via")));
  EXPECT_FALSE(facts.derived(facts.relationKindNamed("next")));
}

/// derived is a ref's mark, never its name or its base; and a ref's name is made or written, not both (DS-1084).
TEST(TestFactsOf, RefusesDerivedAsARefsNameOrBaseAndANameDerivedOnlyInOneKind) {
  const auto load = [](const std::string& refs) {
    Engine engine;
    engine.loadIr(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [)" + refs + "]}]}"));
  };
  EXPECT_THROW(load(R"({"name": "s", "parent": "static", "refs": [{"name": "derived", "target": "s", "min": 0, "max": null, "base": "about"}]})"),
               drift::dd::LoadError);
  EXPECT_THROW(load(R"({"name": "s", "parent": "static", "refs": [{"name": "via", "target": "s", "min": 0, "max": null, "base": "derived"}]})"),
               drift::dd::LoadError);
  EXPECT_THROW(load(R"({"name": "s", "parent": "static", "refs": [{"name": "via", "target": "s", "min": 0, "max": null, "base": "about", "derived": true}]},
                       {"name": "t", "parent": "static", "refs": [{"name": "via", "target": "t", "min": 0, "max": null, "base": "about"}]})"),
               drift::dd::LoadError);
  EXPECT_NO_THROW(load(R"({"name": "s", "parent": "static", "refs": [{"name": "via", "target": "s", "min": 0, "max": null, "base": "about", "derived": true}]},
                          {"name": "t", "parent": "static", "refs": [{"name": "via", "target": "t", "min": 0, "max": null, "base": "about", "derived": true}]})"));
}
