// dd meaning, end to end (DS-1045, REQ-01490-1): over two versions of a domain and an instance document, every new
// finding is put down to one change, every predicted instance shows one; the same versions on disk and on stdin say
// the same; a domain against itself changes nothing.
#include <gtest/gtest.h>

#include <map>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestDdMeaning : public ::testing::Test {
 public:
  static fs::path fixture(const std::string& name) { return fs::path(DD_ENGINE_FIXTURES) / "meaning" / name; }
  static fs::path driftspec() { return fs::path(DD_ENGINE_FIXTURES).parent_path().parent_path().parent_path() / "domains" / "driftspec"; }
  static fs::path shop() { return fs::path(DD_ENGINE_FIXTURES) / "driftspec" / "ds" / "shop.instances.json"; }

  static Json meaning(const std::vector<std::string>& args, const std::string& stdinText = "") {
    std::istringstream in(stdinText);
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(Commands::run(args, in, out, err), 0) << err.str();
    return Json::parse(out.str());
  }
  static Json fixtureMeaning() {
    return meaning({"meaning", fixture("before.json").string(), fixture("after.json").string(), "--instances",
                    fixture("instances.json").string()});
  }
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_F(TestDdMeaning, GivesTheFixturesChangesTheirVerdicts) {
  const Json m = fixtureMeaning();
  EXPECT_EQ(m["matching"], "ladder");
  EXPECT_EQ(m["verdicts"], Json::parse(R"({"breaking": 7, "checks": 1, "neutral": 0, "cosmetic": 2})"));
}

TEST_F(TestDdMeaning, PredictsReachesAndObservesTheFixturesInstances) {
  const Json c = fixtureMeaning()["counts"];
  EXPECT_EQ(c["instances_predicted"], 5);
  EXPECT_EQ(c["instances_observed"], 5);
  EXPECT_EQ(c["reached"], 1);
  EXPECT_EQ(c["observed"], 12);
}

TEST_F(TestDdMeaning, PutsEveryNewFindingDownToOneChangeAndShowsEveryPrediction) {
  const Json m = fixtureMeaning();
  EXPECT_EQ(m["counts"]["by_schema"], 10);
  EXPECT_EQ(m["counts"]["by_check"], 2);
  EXPECT_EQ(m["counts"]["unattributed"], 0);
  EXPECT_EQ(m["counts"]["unobserved"], 0);
  for (const Json& f : m["observed"]) EXPECT_FALSE(f["key"].get<std::string>().empty()) << f.dump();
}

TEST_F(TestDdMeaning, SaysTheSameOfTheDriftspecDomainOnStdinAsOnDisk) {
  Json given = {{"before", Json::array()}, {"after", Json::array()}};
  for (const auto& entry : fs::recursive_directory_iterator(driftspec()))
    if (entry.path().extension() == ".dd") {
      const Json file = Json::array({fs::relative(entry.path(), driftspec().parent_path()).string(), text(entry.path())});
      given["before"].push_back(file);
      given["after"].push_back(file);
    }
  std::ifstream in(shop());
  given["instances"] = Json::parse(in);
  const Json fromStdin = meaning({"meaning", "--stdin"}, given.dump());
  const Json fromDisk = meaning({"meaning", driftspec().string(), driftspec().string(), "--instances", shop().string()});
  EXPECT_EQ(fromStdin, fromDisk);
  EXPECT_TRUE(fromDisk["changes"].empty());  // a domain against itself
  EXPECT_EQ(fromDisk["counts"]["observed"], 0);
}

TEST_F(TestDdMeaning, ReadsMembersMovedUpFromTwoKindsToTheirCommonParentAsOneMergeBreakingNothing) {
  const Json m = meaning({"meaning", fixture("merge-before.json").string(), fixture("merge-after.json").string(),
                          "--instances", fixture("merge-instances.json").string()});
  ASSERT_EQ(m["changes"].size(), 2u);
  for (const auto& c : m["changes"]) {
    EXPECT_EQ(c["rule"], "lifted");
    EXPECT_EQ(c["verdict"], "neutral");
  }
  EXPECT_EQ(m["verdicts"]["breaking"], 0);
  EXPECT_TRUE(m["predicted"].empty());
  EXPECT_EQ(m["counts"]["observed"], 0);
}

TEST_F(TestDdMeaning, ReadsAnExtractedParentAsNeutralAndAKindThatLosesWhatItWasAsBreaking) {
  // DS-1067: the trait boxy become crate's and sack's abstract parent breaks nothing; crate dropping boxy does
  auto verdicts = [this](const char* after) {
    std::map<std::string, std::string> out;
    const Json m = meaning({"meaning", fixture("hier-before.json").string(), fixture(after).string(), "--instances",
                            fixture("merge-instances.json").string()});
    for (const auto& c : m["changes"]) out[c["key"].get<std::string>()] = c["verdict"].get<std::string>();
    return out;
  };
  EXPECT_EQ(verdicts("hier-extract.json"), (std::map<std::string, std::string>{
                                               {"d:boxy", "neutral"}, {"d:crate", "neutral"}, {"d:sack", "neutral"}}));
  EXPECT_EQ(verdicts("hier-lost.json"), (std::map<std::string, std::string>{{"d:crate", "breaking"}}));
}

TEST_F(TestDdMeaning, PairsARenameAndALiftThroughTheLadder) {
  const Json m = meaning({"meaning", fixture("lift-before.json").string(), fixture("lift-after.json").string(), "--instances",
                          fixture("lift-instances.json").string()});
  EXPECT_EQ(m["matching"], "ladder");
  ASSERT_EQ(m["changes"].size(), 2u);
  EXPECT_EQ(m["changes"][0]["from"], "d:box.size");
  EXPECT_EQ(m["changes"][0]["verdict"], "breaking");
  EXPECT_EQ(m["changes"][1]["from"], "d:crate.stamp");
  EXPECT_EQ(m["changes"][1]["verdict"], "neutral");
  EXPECT_EQ(m["predicted"][0]["key"], "d:box.bulk");
  EXPECT_EQ(m["counts"]["unattributed"], 0);
  EXPECT_EQ(m["counts"]["unobserved"], 0);
}
