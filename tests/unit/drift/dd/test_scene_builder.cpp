// SceneBuilder (DS-1076): a domain's boxes, links and rules in one scene document.
#include <gtest/gtest.h>

#include <string>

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
  EXPECT_FALSE(doc.categories.empty());
}
