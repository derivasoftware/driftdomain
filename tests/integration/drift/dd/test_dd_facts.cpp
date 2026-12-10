// dd facts, end to end (DS-1044): the driftspec domain's .dd files and the shop case ds exported, named on disk or given
// as a file set on stdin, give the same facts; a version read from git is given the second way and touches no disk.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestDdFacts : public ::testing::Test {
 public:
  static fs::path domain() { return fs::path(DD_ENGINE_FIXTURES).parent_path().parent_path().parent_path() / "domains" / "driftspec"; }
  static fs::path shop() { return fs::path(DD_ENGINE_FIXTURES) / "driftspec" / "ds" / "shop.instances.json"; }

  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_F(TestDdFacts, GivesTheSameFactsFromFilesOnDiskAndFromTheSameFilesOnStdin) {
  std::ostringstream fromDisk;
  std::ostringstream err;
  std::istringstream none;
  ASSERT_EQ(Commands::run({"facts", "--revision", "r1", "--instances", shop().string(), domain().string()}, none, fromDisk, err), 0) << err.str();

  Json given = {{"domain", Json::array()}, {"instances", Json::parse(text(shop()))}, {"revision", "r1"}};
  for (const std::string& path : drift::dd::Reader::files({domain().string()})) given["domain"].push_back({path, text(path)});
  std::istringstream in(given.dump());
  std::ostringstream fromStdin;
  ASSERT_EQ(Commands::run({"facts", "--stdin"}, in, fromStdin, err), 0) << err.str();

  EXPECT_EQ(fromStdin.str(), fromDisk.str());
  const Json facts = Json::parse(fromDisk.str());
  EXPECT_EQ(facts["frame"]["tool"], "driftdomain");
  EXPECT_EQ(facts["frame"]["revision"], "r1");
  EXPECT_FALSE(facts["kinds"].empty());
  EXPECT_FALSE(facts["entities"].empty());
  EXPECT_FALSE(facts["findings"].empty());
}

TEST_F(TestDdFacts, GivesADomainsFactsWithNoInstances) {
  std::ostringstream out;
  std::ostringstream err;
  std::istringstream none;
  ASSERT_EQ(Commands::run({"facts", domain().string()}, none, out, err), 0) << err.str();
  const Json facts = Json::parse(out.str());
  EXPECT_FALSE(facts["kinds"].empty());
  EXPECT_FALSE(facts["fields"].empty());
  EXPECT_TRUE(facts["entities"].empty());
}
