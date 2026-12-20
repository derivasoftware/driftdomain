// DomainFacts (DS-1044): a domain's declarations as the model, keyed as the proof of concept keyed them.
#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "drift/core/facts/FactBase.hpp"
#include "drift/dd/DomainFacts.hpp"

using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;
using drift::dd::DomainFacts;
using drift::dd::Json;

namespace {

/// d: an enum, a trait, box (a text attribute with a rule, a ref to box or part, a transition, a rule) and part, a
/// ref and an attribute both named owns, two checks of one code, a code, a relation, a type and one of each view part.
Json document() {
  return Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d",
    "enums": [{"name": "status", "values": ["a", "b"], "family": "status"}],
    "traits": [{"name": "named", "attributes": [{"name": "label", "type": "text"}]}],
    "entities": [
      {"name": "m.box", "parent": "static", "traits": ["named"], "meaning": "a box", "module": "m",
       "attributes": [{"name": "note", "type": "text", "optional": true, "default": null, "rules": ["note != \"\""]},
                      {"name": "owns", "type": "name"}],
       "refs": [{"name": "owns", "target": ["m.box", "m.part"], "min": 0, "max": null, "base": "contains"}],
       "transitions": ["draft -> done"], "rules": ["size >= 0"],
       "drawn": {"letter": "B", "location": {"file": "a.dd", "line": 9}}},
      {"name": "m.part", "parent": "m.box", "refs": [{"name": "far", "target": "e:thing", "base": "about"}]},
      {"name": "m.far", "parent": "e:base"}],
    "checks": [{"code": "W-X", "severity": "warning", "message": "first"}, {"code": "W-X", "severity": "warning", "message": "second"}],
    "codes": [{"code": "W-X", "severity": "warning", "meaning": "it", "fix": "do", "note": "of it"}],
    "relations": [{"name": "refers", "base": "about", "from": {"entity": "*"}}],
    "types": [{"name": "name", "base": "text"}],
    "words": {"box": "Box"}}]})");
}

std::vector<std::string> targets(const FactBase& facts, std::string_view relation, std::string_view from) {
  std::vector<std::string> out;
  for (const std::uint32_t row : facts.outgoing(facts.relationKindNamed(relation), from)) out.emplace_back(facts.to(row));
  return out;
}

std::string kindOf(const FactBase& facts, std::string_view key) {
  const std::uint32_t e = facts.entityOf(key);
  return e == FactBase::none() ? std::string("<none>") : std::string(facts.kindName(facts.kindOf(e)));
}

}  // namespace

TEST(TestDomainFacts, KeysEachDeclarationAsTheProofOfConceptDid) {
  const FactBase facts = DomainFacts::of(document(), "");
  EXPECT_EQ(kindOf(facts, "d"), "domain");
  EXPECT_EQ(kindOf(facts, "d:status"), "enum");
  EXPECT_EQ(kindOf(facts, "d:named"), "trait");
  EXPECT_EQ(kindOf(facts, "d:named.label"), "attribute");
  EXPECT_EQ(kindOf(facts, "d:m.box"), "entity");
  EXPECT_EQ(kindOf(facts, "d:m.box.note"), "attribute");
  EXPECT_EQ(kindOf(facts, "d:m.box.note#rule0"), "rule");
  EXPECT_EQ(kindOf(facts, "d:m.box~draft -> done"), "transition");
  EXPECT_EQ(kindOf(facts, "d:m.box#rule:size >= 0"), "rule");
  EXPECT_EQ(kindOf(facts, "d:check:W-X"), "check");
  EXPECT_EQ(kindOf(facts, "d:code:W-X"), "code");
  EXPECT_EQ(kindOf(facts, "d:relation:refers"), "relation");
  EXPECT_EQ(kindOf(facts, "d:type:name"), "type");
  EXPECT_EQ(kindOf(facts, "d:words:box"), "words");
  EXPECT_EQ(kindOf(facts, "d:m.box#drawn"), "drawn");  // the view parts: words and an entity's drawn block (DS-1353)
  EXPECT_EQ(kindOf(facts, "d:notation:box"), "<none>");
  EXPECT_EQ(facts.parentKey(facts.entityOf("d:m.box.note#rule0")), "d:m.box.note");
  EXPECT_EQ(facts.parentKey(facts.entityOf("d:m.box")), "d");
}

TEST(TestDomainFacts, TellsADeclarationMadeAgainApartByItsPlace) {
  const FactBase facts = DomainFacts::of(document(), "");
  EXPECT_EQ(kindOf(facts, "d:m.box.owns"), "attribute");
  EXPECT_EQ(kindOf(facts, "d:m.box.owns#2"), "ref");
  EXPECT_EQ(facts.valueOf(facts.entityOf("d:check:W-X"), "message"), std::optional<std::string_view>("first"));
  EXPECT_EQ(facts.valueOf(facts.entityOf("d:check:W-X#2"), "message"), std::optional<std::string_view>("second"));
}

TEST(TestDomainFacts, RelatesAnEntityToItsParentAndEachKindItsRefsName) {
  const FactBase facts = DomainFacts::of(document(), "");
  EXPECT_EQ(targets(facts, "inherits", "d:m.part"), std::vector<std::string>{"d:m.box"});
  EXPECT_EQ(targets(facts, "inherits", "d:m.box"), std::vector<std::string>{"d:static"});
  EXPECT_EQ(targets(facts, "ref", "d:m.box"), (std::vector<std::string>{"d:m.box", "d:m.part"}));
  EXPECT_EQ(targets(facts, "ref", "d:m.part"), std::vector<std::string>{"e:thing"});  // another domain's, as written
  EXPECT_EQ(targets(facts, "inherits", "d:m.far"), std::vector<std::string>{"e:base"});
}

TEST(TestDomainFacts, KeepsWhatTheDocumentWritesButNamesAndChildrenWithTheirClasses) {
  const FactBase facts = DomainFacts::of(document(), "");
  const std::uint32_t box = facts.entityOf("d:m.box");
  EXPECT_EQ(facts.valueOf(box, "module"), std::optional<std::string_view>("m"));
  EXPECT_EQ(facts.valueOf(box, "traits"), std::optional<std::string_view>(R"(["named"])"));
  EXPECT_FALSE(facts.valueOf(box, "attributes").has_value());
  EXPECT_FALSE(facts.valueOf(box, "name").has_value());
  EXPECT_FALSE(facts.valueOf(facts.entityOf("d:m.box.note"), "default").has_value());  // written null: none
  EXPECT_EQ(facts.valueOf(facts.entityOf("d:status"), "family"), std::optional<std::string_view>("status"));
  EXPECT_EQ(facts.classOf(facts.fieldNamed("entity", "meaning")), FieldClass::Prose);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("check", "message")), FieldClass::Prose);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("code", "fix")), FieldClass::Prose);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("code", "note")), FieldClass::Prose);  // DS-1183
  EXPECT_EQ(facts.classOf(facts.fieldNamed("attribute", "type")), FieldClass::Semantic);
}

TEST(TestDomainFacts, GivesEachKindOfDeclarationItsPerspectiveAndTheFrame) {
  const FactBase facts = DomainFacts::of(document(), "r9");
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("entity")), Perspective::Static);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("rule")), Perspective::Logic);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("check")), Perspective::Logic);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("transition")), Perspective::Dynamic);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("drawn")), Perspective::View);  // an entity's drawn block (DS-1353)
  EXPECT_EQ(facts.childrenOf(facts.kindNamed("attribute")), drift::core::facts::Containment::Ordered);  // rules by place
  EXPECT_EQ(facts.childrenOf(facts.kindNamed("entity")), drift::core::facts::Containment::Keyed);
  EXPECT_EQ(facts.frame().tool, "driftdomain");
  EXPECT_EQ(facts.frame().revision, "r9");
  EXPECT_EQ(facts.frame().roots, std::vector<std::string>{"d"});
  EXPECT_TRUE(facts.sealed());
}
