// SceneWords (DS-1335): the words dd declares to driftcore, read from a domain's IR.
#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

#include "drift/core/scene/Vocabulary.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/SceneWords.hpp"

using drift::core::scene::Role;
using drift::core::scene::TagFilter;
using drift::dd::Json;
using drift::dd::SceneWords;

TEST(TestSceneWords, DeclaresEachKindWithItsRoleAndEachRowWithDdsNotation) {
  std::map<std::string, drift::core::scene::SceneKind> by;
  for (const auto& k : SceneWords::kinds()) by[k.name] = k;
  EXPECT_EQ(by["domain"].role, Role::Container);
  EXPECT_EQ(by["entity"].role, Role::Type);
  EXPECT_EQ(by["trait"].role, Role::Contract);
  EXPECT_EQ(by["enum"].role, Role::Value);
  EXPECT_EQ(by["attribute"].notation, "{name}: {type}{mult}{ = default}");
  EXPECT_EQ(by["ref"].notation, "{name} -> {type} [{mult}]{ : detail}");
  EXPECT_EQ(by["entity"].notation, "");
}

TEST(TestSceneWords, DeclaresEverySourceAnAttributeSaysAsATagWrittenAndPerspectiveNotWritten) {
  const Json ir = Json::parse(R"({"domains": [{"name": "zoo", "entities": [{"name": "m.cat", "attributes": [
    {"name": "age", "type": "int", "source": "computed"}, {"name": "tier", "type": "text", "source": "layer core"}],
    "refs": []}], "traits": [], "enums": [], "checks": []}]})");
  std::map<std::string, bool> shown;
  for (const auto& t : SceneWords::tags(ir)) shown[t.name] = t.shown;
  EXPECT_TRUE(shown.at("syntax"));
  EXPECT_TRUE(shown.at("derived"));
  EXPECT_TRUE(shown.at("layer"));
  EXPECT_TRUE(shown.at("computed"));
  EXPECT_FALSE(shown.at("perspective"));
  EXPECT_NO_THROW(drift::core::scene::Vocabulary{SceneWords::declared(ir)});
  for (const auto& t : SceneWords::tags(ir)) EXPECT_EQ(t.filter, TagFilter::None) << t.name;  // no concept and no group (DS-1377)
}

TEST(TestSceneWords, DeclaresTheMarkAndTheGroupsInUseAsFilters) {
  const Json ir = Json::parse(R"({"domains": [
    {"name": "zoo", "tags": [{"name": "wild", "meaning": "not kept"}, {"name": "idle", "meaning": "of no one"}, {"name": "fed", "meaning": "by hand"}],
     "entities": [{"name": "m.cat", "concept": true, "tags": ["fed", "wild"]}, {"name": "m.box"}]},
    {"name": "farm", "tags": [{"name": "fed", "meaning": "of the farm"}], "entities": []}]})");
  std::vector<std::string> filters;
  for (const auto& t : SceneWords::tags(ir))
    if (t.filter != TagFilter::None) filters.push_back(t.name + (t.filter == TagFilter::Mark ? " mark: " : " group: ") + t.title);
  EXPECT_EQ(filters, (std::vector<std::string>{"concept mark: concepts", "wild group: not kept", "fed group: by hand"}));
}
