// ScenePlacer (DS-1076): a domain's boxes, nested as its modules nest, measured for the core to place with its packing
// engine (DS-1348).
#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "DdPlacement.hpp"
#include "drift/core/scene/Placer.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/ScenePlacer.hpp"

using drift::core::scene::Node;
using drift::core::scene::SceneDocument;
using drift::dd::Json;
using drift::dd::ScenePlacer;

TEST(TestScenePlacer, NestsAModuleInTheModuleItsNameIsUnderAndAUnitsRowsInTheUnit) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo",
    "entities": [{"name": "beasts.birds.bird", "parent": "static", "attributes": [{"name": "wings", "type": "int"}], "refs": []},
                 {"name": "beasts.cat", "parent": "static", "attributes": [], "refs": []}],
    "traits": [], "enums": [{"name": "beasts.diet", "values": ["meat", "plants"]}]}]})");
  const SceneDocument doc = ScenePlacer(ir, Json::object()).place();
  std::map<std::string, Node> by;
  for (const Node& n : doc.nodes) by[n.id] = n;
  EXPECT_EQ(doc.nodes.front().id, "zoo");  // parents first
  EXPECT_EQ(by.at("zoo:beasts").parent, "zoo");
  EXPECT_EQ(by.at("zoo:beasts.birds").parent, "zoo:beasts");
  EXPECT_EQ(by.at("zoo:beasts.birds.bird").parent, "zoo:beasts.birds");
  EXPECT_EQ(by.at("zoo:beasts.birds.bird#attr:wings").kind, "row");
  EXPECT_EQ(by.at("zoo:beasts.diet#value:meat").label, "meat, plants");
  EXPECT_EQ(by.at("zoo:beasts.diet#value:meat").stereotype, "value");
  EXPECT_EQ(by.at("zoo:beasts.diet").stereotype, "enum");
  const auto boxes = drift::dd::testing::coreBoxes(doc);
  EXPECT_GE(boxes.at("zoo:beasts.cat").h, 50);  // no rows, still tall enough for the viewer to write its name
  EXPECT_DOUBLE_EQ(drift::core::scene::Placer(doc, doc.placement).place({}).world.w, boxes.at("zoo").w);
  EXPECT_EQ(ScenePlacer::id("zoo", "beasts.cat"), "zoo:beasts.cat");
  EXPECT_EQ(ScenePlacer::row("zoo:beasts.cat", "attr", "name"), "zoo:beasts.cat#attr:name");
}

// the viewer writes a module's name above it when its head is too short on screen: there is room for it, on no box
TEST(TestScenePlacer, LeavesRoomAboveEveryModuleForTheNameTheViewerWritesThere) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo",
    "entities": [{"name": "beasts.cat", "parent": "static", "attributes": [], "refs": []},
                 {"name": "beasts.birds.bird", "parent": "static", "attributes": [], "refs": []}], "traits": [], "enums": []}]})");
  const auto by = drift::dd::testing::coreBoxes(ScenePlacer(ir, Json::object()).place());
  const auto& zoo = by.at("zoo");
  const auto& beasts = by.at("zoo:beasts");
  const auto& birds = by.at("zoo:beasts.birds");
  const auto& cat = by.at("zoo:beasts.cat");
  EXPECT_GE(beasts.y - zoo.y, 90 + 56);  // the package's own head, and the room above its first module
  const bool below = birds.y >= cat.y + cat.h;
  EXPECT_GE(below ? birds.y - (cat.y + cat.h) : birds.y - (beasts.y + 46), 56);
}

// a box is as wide as the viewer writes its longest row, so that a row is read whole when the box is
TEST(TestScenePlacer, MakesAUnitAsWideAsItsLongestRowUpToItsWidest) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "entities": [
    {"name": "m.short", "parent": "static", "attributes": [{"name": "a", "type": "int"}], "refs": []},
    {"name": "m.long", "parent": "static", "attributes": [{"name": "a-rather-long-attribute-name", "type": "map<text, text>"}], "refs": []},
    {"name": "m.huge", "parent": "static", "attributes": [{"name": "a", "type": "text"}], "refs": [{"name": "r",
      "target": "m.short | m.long | m.huge | m.short | m.long | m.huge | m.short | m.long | m.huge | m.short | m.long | m.huge | m.short | m.long | m.huge | m.short | m.long | m.huge | m.short | m.long | m.huge | m.short | m.long | m.huge",
      "min": 0, "max": null}]}], "traits": [], "enums": []}]})");
  const auto by = drift::dd::testing::coreBoxes(ScenePlacer(ir, Json::object()).place());
  EXPECT_DOUBLE_EQ(by.at("zoo:m.short").w, 200);
  const double longest = std::string("a-rather-long-attribute-name: map<text, text>").size() * 5.17 + 20;
  EXPECT_NEAR(by.at("zoo:m.long").w, longest, 0.01);
  EXPECT_DOUBLE_EQ(by.at("zoo:m.huge").w, 560);
}

// the viewer writes a unit's bases in another module after its name: the head is as wide as both
TEST(TestScenePlacer, MakesAHeadWideEnoughForTheBasesTheViewerWritesAfterIt) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "entities": [
    {"name": "far.a-base-with-a-long-name", "parent": "static", "attributes": [], "refs": []},
    {"name": "m.near", "parent": "static", "attributes": [], "refs": []},
    {"name": "m.sub", "parent": "m.near", "attributes": [], "refs": []},
    {"name": "m.unit", "parent": "far.a-base-with-a-long-name", "traits": ["m.near"], "attributes": [], "refs": []},
    {"name": "far.another-base-with-a-longer-name", "parent": "static", "attributes": [], "refs": []},
    {"name": "m.many", "parent": "far.a-base-with-a-long-name", "traits": ["far.another-base-with-a-longer-name"],
     "attributes": [], "refs": []}],
    "traits": [], "enums": []}]})");
  const auto by = drift::dd::testing::coreBoxes(ScenePlacer(ir, Json::object()).place());
  EXPECT_DOUBLE_EQ(by.at("zoo:m.sub").w, 200);  // a base in its own module is a line, not words
  EXPECT_NEAR(by.at("zoo:m.unit").w, (4 + (3 + 23) * 0.85) * 7.23 + 40, 0.01);
  EXPECT_DOUBLE_EQ(by.at("zoo:m.many").w, 260);  // past which the viewer cuts them, so the whole domain stays named
}

// DS-1377: a concept is read as one piece; what is no concept keeps the rows it declares
TEST(TestScenePlacer, GivesAConceptWhatItInheritsAfterItsOwnEachRowWithItsOrigin) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "entities": [
    {"name": "m.animal", "parent": "static", "traits": ["m.named"], "attributes": [{"name": "age", "type": "int"}, {"name": "name", "type": "int"}],
     "refs": [{"name": "vet", "target": "m.vet", "min": 0, "max": 1, "base": "refs"}]},
    {"name": "m.cat", "parent": "m.animal", "concept": true, "traits": ["m.furry"], "attributes": [{"name": "age", "type": "text"}], "refs": []},
    {"name": "m.dog", "parent": "m.animal", "attributes": [], "refs": []},
    {"name": "m.vet", "parent": "static", "attributes": [], "refs": []}],
    "traits": [{"name": "m.named", "attributes": [{"name": "name", "type": "text"}], "refs": []},
               {"name": "m.furry", "attributes": [{"name": "coat", "type": "text"}], "refs": []}], "enums": []}],
    "layers": [{"name": "care", "relations": [], "extensions": [{"entity": "zoo:m.animal", "attributes": [{"name": "chip", "type": "text"}]}]}]})");
  std::vector<std::string> cat, dog;
  for (const Node& n : ScenePlacer(ir, Json::object()).place().nodes) {
    if (n.parent == "zoo:m.cat") cat.push_back(n.id.substr(n.id.find('#')) + " < " + n.from);
    if (n.parent == "zoo:m.dog") dog.push_back(n.id);
  }
  EXPECT_EQ(cat, (std::vector<std::string>{"#attr:age < ", "#attr:coat < zoo:m.furry", "#attr:name < zoo:m.animal", "#attr@care:chip < zoo:m.animal",
                                           "#ref:vet < zoo:m.animal"}));
  EXPECT_TRUE(dog.empty());
}

TEST(TestScenePlacer, MakesAConceptWideEnoughForTheOriginOfItsRows) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "entities": [
    {"name": "m.animal", "parent": "static", "attributes": [{"name": "a-rather-long-attribute-name", "type": "map<text, text>"}], "refs": []},
    {"name": "m.cat", "parent": "m.animal", "concept": true, "attributes": [], "refs": []}], "traits": [], "enums": []}]})");
  const auto by = drift::dd::testing::coreBoxes(ScenePlacer(ir, Json::object()).place());
  EXPECT_NEAR(by.at("zoo:m.cat").w - by.at("zoo:m.animal").w, std::string("< animal").size() * 0.8 * 5.17 + 6, 0.01);
}

// DS-1333's friction 4: a unit's attribute and ref of one name are two rows, so each row's identity carries its kind
TEST(TestScenePlacer, GivesEachRowAnIdentityWithItsKindSoNoTwoRowsShareOne) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "entities": [
    {"name": "m.animal", "parent": "static", "attributes": [{"name": "owns", "type": "int"}],
     "refs": [{"name": "owns", "target": "m.animal", "min": 0, "max": null}]}], "traits": [], "enums": []}],
    "layers": [{"name": "farm", "relations": [{"name": "owns", "from": {"entity": "zoo:m.animal"},
                                               "to": {"entity": "zoo:m.animal"}, "base": "refs"}],
                "extensions": []}]})");
  const SceneDocument doc = ScenePlacer(ir, Json::object()).place();
  std::set<std::string> ids;
  for (const Node& n : doc.nodes) EXPECT_TRUE(ids.insert(n.id).second) << n.id;
  EXPECT_TRUE(ids.count("zoo:m.animal#attr:owns"));
  EXPECT_TRUE(ids.count("zoo:m.animal#ref:owns"));
  EXPECT_TRUE(ids.count("zoo:m.animal#ref@farm:owns"));
}

// DS-1347: each node carries what it asks of its box and the document dd's profile, so the core places every box
// where dd's own frames put it
TEST(TestScenePlacer, GivesTheCoreTheMeasuresAndTheProfileItPlacesTheSameBoxesFrom) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo",
    "entities": [{"name": "loose", "parent": "static", "attributes": [{"name": "a", "type": "int"}], "refs": []},
                 {"name": "beasts.birds.bird", "parent": "beasts.animal", "attributes": [{"name": "wings", "type": "int"}], "refs": []},
                 {"name": "beasts.animal", "parent": "static", "attributes": [{"name": "a-rather-long-attribute-name", "type": "text"}],
                  "refs": [{"name": "mother", "target": "beasts.animal", "min": 0, "max": 1}]},
                 {"name": "beasts.cat", "parent": "beasts.animal", "attributes": [], "refs": []},
                 {"name": "plants.tree", "parent": "static", "attributes": [], "refs": []}],
    "traits": [], "enums": [{"name": "beasts.diet", "values": ["meat", "plants"]}]}]})");
  const ScenePlacer placer(ir, Json::object());
  const SceneDocument doc = placer.place();
  const auto dd = drift::dd::testing::ddBoxes(placer);
  std::map<std::string, Node> by;
  for (const Node& n : doc.nodes) by[n.id] = n;
  EXPECT_GT(by.at("zoo:beasts.animal").measures.head, 0);
  EXPECT_NEAR(by.at("zoo:beasts.animal#attr:a-rather-long-attribute-name").measures.text,
              std::string("a-rather-long-attribute-name: text").size() * 5.17 + 20, 0.01);
  EXPECT_NEAR(by.at("zoo:beasts.animal#attr:a-rather-long-attribute-name").measures.name,
              std::string("a-rather-long-attribute-name").size() * 5.17 + 20, 0.01);
  const auto placed = drift::core::scene::Placer(doc, doc.placement).place({});
  for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
    const auto& tool = dd.at(doc.nodes[i].id);
    const auto& core = placed.boxes[i];
    EXPECT_TRUE(placed.shown[i]) << doc.nodes[i].id;
    EXPECT_NEAR(core.x, tool.x, 1e-6) << doc.nodes[i].id;
    EXPECT_NEAR(core.y, tool.y, 1e-6) << doc.nodes[i].id;
    EXPECT_NEAR(core.w, tool.w, 1e-6) << doc.nodes[i].id;
    EXPECT_NEAR(core.h, tool.h, 1e-6) << doc.nodes[i].id;
  }
  const auto& zoo = dd.at("zoo");  // dd's one domain fills the world
  EXPECT_NEAR(placed.world.w, zoo.w, 1e-6);
  EXPECT_NEAR(placed.world.h, zoo.h, 1e-6);
}
