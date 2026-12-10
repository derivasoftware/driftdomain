// Ordered contains refs, end to end (DS-1044): the driftspec domain marks a sequence's messages and frames and a
// diagram's steps ordered; dd read writes the mark, dd facts knows those kinds' children by their place and every other
// kind's by name, and a domain that marks a ref ordered that does not contain is refused.
#include <gtest/gtest.h>

#include <filesystem>
#include <set>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestOrderedRefs : public ::testing::Test {
 public:
  static fs::path domain() { return fs::path(DD_ENGINE_FIXTURES).parent_path().parent_path().parent_path() / "domains" / "driftspec"; }
};

TEST_F(TestOrderedRefs, KnowsASequencesAndADiagramsChildrenByTheirPlace) {
  const Json document = drift::dd::Reader::document(drift::dd::Reader::files({domain().string()}));
  std::set<std::string> ordered;
  for (const Json& dom : document["domains"])
    for (const char* group : {"traits", "entities"})
      for (const Json& x : dom.value(group, Json::array()))
        for (const Json& r : x.value("refs", Json::array()))
          if (r.value("ordered", false)) ordered.insert(x["name"].get<std::string>() + "." + r["name"].get<std::string>());
  EXPECT_EQ(ordered, (std::set<std::string>{"behaviour.sequenced.frames", "behaviour.sequenced.messages", "views.diagram.steps"}));

  std::istringstream in;
  std::ostringstream out;
  std::ostringstream err;
  ASSERT_EQ(Commands::run({"facts", domain().string()}, in, out, err), 0) << err.str();
  std::set<std::string> byPlace;
  const Json facts = Json::parse(out.str());
  ASSERT_FALSE(facts["kinds"].empty()) << out.str().substr(0, 300);
  for (const Json& k : facts["kinds"])
    if (k["children"] == "ordered") byPlace.insert(k["name"].get<std::string>());
  EXPECT_EQ(byPlace, (std::set<std::string>{"driftspec:behaviour.frame", "driftspec:behaviour.sequence", "driftspec:views.diagram"}));
}

TEST_F(TestOrderedRefs, RefusesADomainThatMarksARefOrderedThatDoesNotContain) {
  std::istringstream in(R"({"domain": [["m.dd", "domain d {\n  entity s : dynamic {\n    ref next -> s [0..1] : about ordered\n  }\n}\n"]]})");
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"facts", "--stdin"}, in, out, err), 2);
  EXPECT_EQ(err.str(), "dd: entity d:s: ref next is ordered but does not contain\n");
}
