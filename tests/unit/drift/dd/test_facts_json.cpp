// FactsJson (DS-1044): a fact base as `dd facts` writes it.
#include <gtest/gtest.h>

#include <map>
#include <string>

#include "drift/core/facts/FactBase.hpp"
#include "drift/dd/FactsJson.hpp"

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;
using drift::dd::FactsJson;
using drift::dd::Json;

TEST(TestFactsJson, WritesEveryPartOfTheBaseInTheOrderWritten) {
  FactBase facts;
  facts.kind("d:req", Perspective::Logic, Containment::Ordered);
  facts.kind("d:box", Perspective::Static, Containment::Keyed);
  facts.relationKind("uses", true);
  facts.field("d:req", "title", FieldClass::Prose);
  facts.field("d:box", "size", FieldClass::Derived);
  facts.entity("d:REQ-1-2", "d:req", "");
  facts.entity("d:B", "d:box", "d:REQ-1-2");
  facts.value("d:REQ-1-2", "title", "A");
  facts.relation("uses", "d:B", "d:REQ-1-2", "");
  facts.finding("W-X", "warning", "d:B", {"d:B"}, "it", "b.dd:4");
  facts.frame({"driftdomain", "0.1.50", "r", {"d"}});
  facts.seal();

  const Json out = FactsJson::of(facts, {{"d:REQ-1-2", "d:REQ-1"}});
  EXPECT_EQ(out["frame"], Json::parse(R"({"tool": "driftdomain", "engine": "0.1.50", "revision": "r", "roots": ["d"]})"));
  EXPECT_EQ(out["kinds"], Json::parse(R"([{"name": "d:req", "perspective": "logic", "children": "ordered"},
                                          {"name": "d:box", "perspective": "static", "children": "keyed"}])"));
  EXPECT_EQ(out["relation_kinds"], Json::parse(R"([{"name": "uses", "derived": true}])"));
  EXPECT_EQ(out["fields"], Json::parse(R"([{"kind": "d:req", "name": "title", "class": "prose"},
                                           {"kind": "d:box", "name": "size", "class": "derived"}])"));
  EXPECT_EQ(out["entities"], Json::parse(R"([
    {"key": "d:REQ-1-2", "kind": "d:req", "parent": "", "values": {"title": "A"}, "lineage": "d:REQ-1"},
    {"key": "d:B", "kind": "d:box", "parent": "d:REQ-1-2", "values": {}}])"));
  EXPECT_EQ(out["relations"], Json::parse(R"([{"kind": "uses", "from": "d:B", "to": "d:REQ-1-2", "qualifier": ""}])"));
  EXPECT_EQ(out["findings"], Json::parse(R"([{"code": "W-X", "severity": "warning", "subject": "d:B", "bound": ["d:B"],
                                             "message": "it", "place": "b.dd:4"}])"));
}

TEST(TestFactsJson, NamesEveryPerspectiveAndClass) {
  FactBase facts;
  facts.kind("a", Perspective::Static, Containment::Keyed);
  facts.kind("b", Perspective::Dynamic, Containment::Keyed);
  facts.kind("c", Perspective::Logic, Containment::Keyed);
  facts.kind("e", Perspective::View, Containment::Keyed);
  facts.field("a", "s", FieldClass::Semantic);
  facts.field("a", "p", FieldClass::Prose);
  facts.field("a", "c", FieldClass::Cosmetic);
  facts.field("a", "d", FieldClass::Derived);
  facts.field("a", "r", FieldClass::Restated);
  facts.seal();
  const Json out = FactsJson::of(facts, {});
  std::string perspectives;
  for (const Json& k : out["kinds"]) perspectives += k["perspective"].get<std::string>() + " ";
  EXPECT_EQ(perspectives, "static dynamic logic view ");
  std::string classes;
  for (const Json& f : out["fields"]) classes += f["class"].get<std::string>() + " ";
  EXPECT_EQ(classes, "semantic prose cosmetic derived restated ");
}
