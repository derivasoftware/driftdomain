// What a store takes for an instance document (DS-1363): what the engine's InstanceLoader takes, refused in its words.
#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/DocumentShape.hpp"

using drift::dd::store::DocumentShape;
using drift::dd::store::Ojson;
using drift::dd::store::Refusal;
using drift::dd::store::Status;

static std::string refusal(const std::string& instance) {
  const Ojson document = Ojson::parse(R"({"ir": "dd-ir/0", "instances": [)" + instance + "]}");
  try {
    DocumentShape::hold(document);
  } catch (const Refusal& refused) {
    EXPECT_EQ(refused.status, Status::Document);
    return refused.what();
  }
  return "";
}

TEST(TestDocumentShape, TakesAnInstanceWithEverythingADocumentWrites) {
  EXPECT_EQ(refusal(R"({"kind": "t:a", "name": "x", "attributes": {"n": 1}, "refs": {"to": ["y"]}, "history": [],
                       "location": {"file": "f", "line": 1}, "ref_locations": {"to": {"y": {"file": "f", "line": 2}}}})"),
            "");
}

TEST(TestDocumentShape, RefusesEachThatIsOfAnotherShapeInTheEnginesWords) {
  const std::vector<std::pair<std::string, std::string>> cases = {
      {"3", "an instance lacks kind or name"},
      {R"({"kind": "t:a"})", "an instance lacks kind or name"},
      {R"({"kind": "t:a", "name": "x", "attributes": []})", "instance x: attributes, refs or history of the wrong shape"},
      {R"({"kind": "t:a", "name": "x", "refs": {"to": "y"}})", "instance x: ref to is not a list"},
      {R"({"kind": "t:a", "name": "x", "refs": {"to": [1]}})", "instance x: ref to names a non-string"},
      {R"({"kind": "t:a", "name": "x", "ref_locations": {"to": []}})", "instance x: ref_locations is not {ref: {target: {file, line}}}"},
      {R"({"kind": "t:a", "name": "x", "location": {"file": "f"}})", "instance x: bad location"}};
  for (const auto& [instance, why] : cases) EXPECT_EQ(refusal(instance), why) << instance;
  EXPECT_THROW(DocumentShape::hold(Ojson::array()), Refusal);
  EXPECT_THROW(DocumentShape::hold(Ojson{{"ir", "dd-ir/1"}, {"instances", Ojson::array()}}), Refusal);
}
