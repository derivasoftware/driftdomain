// SceneFacts (DS-1076): what a domain says that ds's scene has no field for, written into the fields it has.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/SceneFacts.hpp"

using drift::dd::Json;
using drift::dd::SceneFacts;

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
  const std::vector<std::pair<std::string, std::string>> categories = facts.categories();
  EXPECT_NE(std::find(categories.begin(), categories.end(), std::make_pair(std::string("beasts.named"), std::string("trait"))), categories.end());
  EXPECT_NE(std::find(categories.begin(), categories.end(), std::make_pair(std::string("beasts.diet"), std::string("enum"))), categories.end());
}

TEST_F(TestSceneFacts, CountsAKindsOwnInstancesOfItsDomainOnItsCardOnlyWhenInstancesAreGiven) {
  EXPECT_EQ(SceneFacts(domain, instances).unit("beasts.cat"), "cat · 2");
  EXPECT_EQ(SceneFacts(domain, instances).unit("beasts.animal"), "animal · 0");
  EXPECT_EQ(SceneFacts(domain, instances).unit("beasts.diet"), "diet");
  EXPECT_EQ(SceneFacts(domain, Json::object()).unit("beasts.cat"), "cat");
}

TEST_F(TestSceneFacts, WritesAnAttributeAndARefAsTheirRowsAndARefsMultiplicityAsALinkDoes) {
  EXPECT_EQ(SceneFacts::attribute(Json::parse(R"({"name": "diet", "type": {"enum": "beasts.diet"}, "optional": true})")), "diet: diet?");
  EXPECT_EQ(SceneFacts::attribute(Json::parse(R"({"name": "wings", "type": "int", "default": 2, "source": "held"})")), "wings: int = 2  «held»");
  const Json one = Json::parse(R"({"name": "keeper", "target": "beasts.animal", "min": 1, "max": 1, "base": "refs"})");
  const Json many = Json::parse(R"({"name": "holds", "target": ["beasts.cat", "beasts.bird"], "min": 0, "max": null})");
  EXPECT_EQ(SceneFacts::ref(one), "keeper -> animal [1] : refs");
  EXPECT_EQ(SceneFacts::ref(many), "holds -> cat | bird [0..*]");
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
  EXPECT_EQ(SceneFacts::ref(derived), "sends -> cat [0..*] : depends  «derived»");
  const Json written = Json::parse(R"({"name": "sends", "target": "m.cat", "min": 0, "max": null, "derived": false})");
  EXPECT_EQ(SceneFacts::ref(written), "sends -> cat [0..*]");
}
