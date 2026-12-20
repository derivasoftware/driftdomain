// SceneFacts (DS-1076): what a domain says that ds's scene has no field for, written into the fields it has.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/core/scene/Vocabulary.hpp"
#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/SceneWords.hpp"

using drift::dd::Json;
using drift::dd::SceneFacts;
using drift::dd::ScenePart;
using drift::dd::SceneWords;

namespace {

/// A row's label as driftcore composes it from dd's parts and tags, with dd's notation of its kind (DS-1335).
std::string written(const char* stereotype, const ScenePart& part, const Json& ir = Json::object()) {
  drift::core::scene::Node n;
  n.kind = "row";
  n.stereotype = stereotype;
  n.member = part.member;
  n.tags = part.tags;
  return drift::core::scene::Vocabulary(SceneWords::declared(ir)).label(n);
}

}  // namespace

class TestSceneFacts : public ::testing::Test {
 protected:
  const Json domain = Json::parse(R"({"name": "zoo",
    "entities": [{"name": "beasts.animal", "parent": "static"}, {"name": "beasts.cat", "parent": "beasts.animal"}],
    "traits": [{"name": "beasts.named"}], "enums": [{"name": "beasts.diet"}]})");
  const Json instances = Json::parse(R"({"instances": [{"kind": "zoo:beasts.cat", "name": "tom"},
    {"kind": "zoo:beasts.cat", "name": "kit"}, {"kind": "pet:beasts.cat", "name": "rex"}]})");
};

TEST_F(TestSceneFacts, GivesAKindThePerspectiveAtTheTopOfItsBases) {
  const SceneFacts facts(domain, Json::object());
  EXPECT_EQ(facts.perspective("beasts.cat"), "static");
  EXPECT_EQ(facts.perspective("beasts.animal"), "static");
}

TEST_F(TestSceneFacts, CountsAKindsOwnInstancesOfItsDomainOnItsCardOnlyWhenInstancesAreGiven) {
  EXPECT_EQ(SceneFacts(domain, instances).unit("beasts.cat"), "cat · 2");
  EXPECT_EQ(SceneFacts(domain, instances).unit("beasts.animal"), "animal · 0");
  EXPECT_EQ(SceneFacts(domain, instances).unit("beasts.diet"), "diet");
  EXPECT_EQ(SceneFacts(domain, Json::object()).unit("beasts.cat"), "cat");
}

TEST_F(TestSceneFacts, WritesAnAttributeAndARefAsTheirRowsAndARefsMultiplicityAsALinkDoes) {
  EXPECT_EQ(written("attribute", SceneFacts::attribute(Json::parse(R"({"name": "diet", "type": {"enum": "beasts.diet"}, "optional": true})"))),
            "diet: diet?");
  const Json wings = Json::parse(R"({"name": "wings", "type": "int", "default": 2, "source": "held"})");
  const ScenePart held = SceneFacts::attribute(wings);
  EXPECT_EQ(held.member.defaultValue, "2");
  ASSERT_EQ(held.tags.size(), 1u);
  EXPECT_EQ(held.tags[0].name, "held");
  EXPECT_EQ(written("attribute", held, wings), "wings: int = 2  «held»");  // a source the IR says is a tag declared
  const Json one = Json::parse(R"({"name": "keeper", "target": "beasts.animal", "min": 1, "max": 1, "base": "refs"})");
  const Json many = Json::parse(R"({"name": "holds", "target": ["beasts.cat", "beasts.bird"], "min": 0, "max": null})");
  EXPECT_EQ(written("ref", SceneFacts::ref(one)), "keeper -> animal [1] : refs");
  EXPECT_EQ(written("ref", SceneFacts::ref(many)), "holds -> cat | bird [0..*]");
  EXPECT_EQ(SceneFacts::ref(many).member.type, "cat | bird");
  EXPECT_EQ(SceneFacts::ref(one).member.detail, "refs");
  EXPECT_EQ(SceneFacts::multiplicity(one), "1");
  EXPECT_EQ(SceneFacts::multiplicity(many), "*");
  EXPECT_EQ(SceneFacts::multiplicity(Json::parse(R"({"min": 0, "max": 1})")), "0..1");
  EXPECT_EQ(SceneFacts::targets(Json::parse(R"({"target": "a.b | c"})")), (std::vector<std::string>{"a.b", "c"}));
}

TEST_F(TestSceneFacts, WritesAnEnumsValuesSeveralToARowAndNoRowWiderThanItHolds) {
  Json declared = Json::parse(R"({"values": []})");
  for (int i = 0; i < 12; ++i) declared["values"].push_back("value" + std::to_string(i));
  const auto rows = SceneFacts::values(declared);
  ASSERT_EQ(rows.size(), 3u);  // "value0, value1, value2, value3" is 30 characters; one more would be 38
  EXPECT_EQ(rows[0], std::make_pair(std::string("value0"), std::string("value0, value1, value2, value3")));
  EXPECT_EQ(rows[2].first, "value8");
}

TEST_F(TestSceneFacts, MarksADerivedRefOnItsRowAsAnAttributesSourceIsMarked) {
  const Json derived = Json::parse(R"({"name": "sends", "target": "m.cat", "min": 0, "max": null, "base": "depends", "derived": true})");
  EXPECT_EQ(written("ref", SceneFacts::ref(derived)), "sends -> cat [0..*] : depends  «derived»");
  const Json plain = Json::parse(R"({"name": "sends", "target": "m.cat", "min": 0, "max": null, "derived": false})");
  EXPECT_EQ(written("ref", SceneFacts::ref(plain)), "sends -> cat [0..*]");
}

// A layer's relation is a ref row with the tag layer NAME, written «layer NAME»; a layer's source is that tag (DS-1335).
TEST_F(TestSceneFacts, GivesALayersRelationAndSourceTheTagLayerWithItsName) {
  const Json rel = Json::parse(R"({"name": "owner", "base": "refs", "from": {"entity": "zoo:beasts.cat"}, "to": {"entity": "org:people.keeper", "many": false}})");
  const ScenePart p = SceneFacts::relation(rel, "keepers");
  EXPECT_EQ(written("ref", p), "owner -> org:people.keeper [0..1] : refs  «layer keepers»");
  ASSERT_EQ(SceneFacts::tagsOf("layer keepers").size(), 1u);
  EXPECT_EQ(SceneFacts::tagsOf("layer keepers")[0].value, "keepers");
  EXPECT_EQ(SceneFacts::tagsOf("syntax")[0].name, "syntax");
  EXPECT_TRUE(SceneFacts::tagsOf("").empty());
}
