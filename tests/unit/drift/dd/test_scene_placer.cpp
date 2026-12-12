// ScenePlacer (DS-1076): a domain's boxes, nested as its modules nest, placed by the core's packing engine.
#include <gtest/gtest.h>

#include <map>
#include <string>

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
  EXPECT_EQ(by.at("zoo:beasts.birds.bird#wings").kind, "row");
  EXPECT_EQ(by.at("zoo:beasts.diet#meat").label, "meat, plants");
  EXPECT_EQ(by.at("zoo:beasts.diet#meat").stereotype, "value");
  EXPECT_EQ(by.at("zoo:beasts.diet").stereotype, "enum");
  EXPECT_GE(by.at("zoo:beasts.cat").full.h, 50);  // no rows, still tall enough for the viewer to write its name
  EXPECT_DOUBLE_EQ(doc.world.w, by.at("zoo").full.w);
  EXPECT_EQ(ScenePlacer::id("zoo", "beasts.cat"), "zoo:beasts.cat");
  EXPECT_EQ(ScenePlacer::row("zoo:beasts.cat", "name"), "zoo:beasts.cat#name");
}

// the viewer writes a module's name above it when its head is too short on screen: there is room for it, on no box
TEST(TestScenePlacer, LeavesRoomAboveEveryModuleForTheNameTheViewerWritesThere) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo",
    "entities": [{"name": "beasts.cat", "parent": "static", "attributes": [], "refs": []},
                 {"name": "beasts.birds.bird", "parent": "static", "attributes": [], "refs": []}], "traits": [], "enums": []}]})");
  std::map<std::string, Node> by;
  for (const Node& n : ScenePlacer(ir, Json::object()).place().nodes) by[n.id] = n;
  const auto& zoo = by.at("zoo").full;
  const auto& beasts = by.at("zoo:beasts").full;
  const auto& birds = by.at("zoo:beasts.birds").full;
  const auto& cat = by.at("zoo:beasts.cat").full;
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
  std::map<std::string, Node> by;
  for (const Node& n : ScenePlacer(ir, Json::object()).place().nodes) by[n.id] = n;
  EXPECT_DOUBLE_EQ(by.at("zoo:m.short").full.w, 200);
  const double longest = std::string("a-rather-long-attribute-name: map<text, text>").size() * 5.17 + 20;
  EXPECT_NEAR(by.at("zoo:m.long").full.w, longest, 0.01);
  EXPECT_DOUBLE_EQ(by.at("zoo:m.huge").full.w, 560);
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
  std::map<std::string, Node> by;
  for (const Node& n : ScenePlacer(ir, Json::object()).place().nodes) by[n.id] = n;
  EXPECT_DOUBLE_EQ(by.at("zoo:m.sub").full.w, 200);  // a base in its own module is a line, not words
  EXPECT_NEAR(by.at("zoo:m.unit").full.w, (4 + (3 + 23) * 0.85) * 7.23 + 40, 0.01);
  EXPECT_DOUBLE_EQ(by.at("zoo:m.many").full.w, 260);  // past which the viewer cuts them, so the whole domain stays named
}
