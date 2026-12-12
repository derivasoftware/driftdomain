// SceneOptions (DS-1076): what dd scene is asked, and the page's options, framed on what --focus names.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/SceneOptions.hpp"

using drift::core::scene::Node;
using drift::core::scene::SceneDocument;
using drift::dd::Json;
using drift::dd::LoadError;
using drift::dd::SceneOptions;

TEST(TestSceneOptions, ReadsTheOptionsInAnyOrderAndTheRestAsTheDomain) {
  const SceneOptions asked({"--focus", "beasts", "a.dd", "-f", "html", "--instances", "i.json", "b"});
  EXPECT_EQ(asked.refused(), "");
  EXPECT_EQ(asked.domains(), (std::vector<std::string>{"a.dd", "b"}));
  EXPECT_EQ(asked.instances(), "i.json");
  EXPECT_TRUE(asked.page());
  EXPECT_FALSE(SceneOptions({"a.dd"}).page());
}

TEST(TestSceneOptions, RefusesNoDomainAnUnknownFormatAFocusWithoutAPageAndAnOptionWithNoValue) {
  EXPECT_NE(SceneOptions({"-f", "html"}).refused(), "");
  EXPECT_NE(SceneOptions({"-f", "svg", "a.dd"}).refused(), "");
  EXPECT_EQ(SceneOptions({"--focus", "m", "a.dd"}).refused(), "--focus frames a page: give -f html");
  EXPECT_EQ(SceneOptions({"a.dd", "--instances"}).refused(), "--instances takes a value");
}

TEST(TestSceneOptions, FramesThePageOnANodeOrOnANameOfADomainOfTheScene) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo"}]})");
  SceneDocument scene;
  Node beasts;
  beasts.id = "zoo:beasts";
  scene.nodes.push_back(beasts);
  const auto options = SceneOptions({"-f", "html", "--focus", "beasts", "--focus", "zoo:beasts", "a.dd"}).options(ir, scene);
  EXPECT_EQ(options.title, "zoo");
  EXPECT_EQ(options.focus, (std::vector<std::string>{"zoo:beasts", "zoo:beasts"}));
  EXPECT_THROW(SceneOptions({"-f", "html", "--focus", "birds", "a.dd"}).options(ir, scene), LoadError);
}

TEST(TestSceneOptions, RefusesANameBoxedInTwoDomainsAndTakesItsFullId) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo"}, {"name": "park"}]})");
  SceneDocument scene;
  for (const char* id : {"zoo:beasts", "park:beasts"}) {
    Node n;
    n.id = id;
    scene.nodes.push_back(n);
  }
  EXPECT_THROW(SceneOptions({"-f", "html", "--focus", "beasts", "a.dd"}).options(ir, scene), LoadError);
  const auto options = SceneOptions({"-f", "html", "--focus", "park:beasts", "a.dd"}).options(ir, scene);
  EXPECT_EQ(options.focus, (std::vector<std::string>{"park:beasts"}));
}
