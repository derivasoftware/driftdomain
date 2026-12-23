// SceneBuilder (DS-1076): a domain's boxes, links and rules in one scene document.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/SceneBuilder.hpp"

using drift::core::scene::Link;
using drift::core::scene::SceneDocument;
using drift::dd::Json;
using drift::dd::SceneBuilder;

TEST(TestSceneBuilder, LinksABaseATraitAndARefThatHoldsAndDrawsNoLinkToWhatIsNotOnTheMap) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo",
    "entities": [{"name": "m.animal", "parent": "static", "traits": ["m.named"], "attributes": [], "refs": [
                   {"name": "young", "target": "m.animal", "min": 0, "max": null, "base": "contains"},
                   {"name": "vet", "target": "elsewhere.vet", "min": 1, "max": 1, "base": "refs"}]},
                 {"name": "m.cat", "parent": "m.animal", "attributes": [], "refs": []}],
    "traits": [{"name": "m.named", "attributes": [], "refs": []}], "enums": [], "checks": []}]})");
  const Json none = Json::object();
  const SceneDocument doc = SceneBuilder(ir, none).build({});
  auto has = [&](const std::string& from, const std::string& to, const std::string& kind) {
    for (const Link& l : doc.links)
      if (l.from == from && l.to == to && l.kind == kind) return true;
    return false;
  };
  EXPECT_TRUE(has("zoo:m.cat", "zoo:m.animal", "inherits"));
  EXPECT_TRUE(has("zoo:m.animal", "zoo:m.named", "realises"));
  EXPECT_TRUE(has("zoo:m.animal#ref:young", "zoo:m.animal", "owns"));
  EXPECT_EQ(doc.links.size(), 3u);  // the vet is on no box of this scene
  // dd declares its words and gives a kind's perspective as a tag of its unit, no category keyed by its identity (DS-1335)
  EXPECT_TRUE(doc.categories.empty());
  EXPECT_FALSE(doc.kinds.empty());
  bool tagged = false;
  for (const auto& n : doc.nodes)
    if (n.id == "zoo:m.cat")
      for (const auto& t : n.tags) tagged = tagged || (t.name == "perspective" && t.value == "static");
  EXPECT_TRUE(tagged);
}

// DS-1377: what a concept inherits is its own on the map: the relation goes from its row too
TEST(TestSceneBuilder, LinksAnInheritedRefFromTheConceptsRowToo) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "entities": [
    {"name": "m.animal", "parent": "static", "attributes": [], "refs": [{"name": "young", "target": "m.animal", "min": 0, "max": null, "base": "contains"}]},
    {"name": "m.cat", "parent": "m.animal", "concept": true, "attributes": [], "refs": []},
    {"name": "m.dog", "parent": "m.animal", "attributes": [], "refs": []}], "traits": [], "enums": [], "checks": []}]})");
  const Json none = Json::object();
  std::vector<std::string> owns;
  for (const Link& l : SceneBuilder(ir, none).build({}).links)
    if (l.kind == "owns") owns.push_back(l.from + " " + l.to + " " + l.multiplicity);
  EXPECT_EQ(owns, (std::vector<std::string>{"zoo:m.animal#ref:young zoo:m.animal 0..*", "zoo:m.cat#ref:young zoo:m.animal 0..*"}));
}
