// dd check, end to end, on types written with a domain's type families inside a map or a collection, and a set over an
// enum (DS-971). Over tests/fixtures/engine/type-families.*, read from tests/fixtures/reader/example-type-families:
// map<text, name>, map<name, count>, list<name> (name : text, count : int) load as their bases and their values are
// checked against them; set<catalogue.mark> takes the enum's values only.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestTypeFamilies : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  static fs::path engine(const std::string& name) { return fs::path(DD_ENGINE_FIXTURES) / name; }
};

TEST_F(TestTypeFamilies, ReadsFamiliesInsideMapsAndCollectionsFromTheDdFiles) {
  std::ostringstream ir;
  std::ostringstream err;
  ASSERT_EQ(drift::dd::Commands::run({"read", (fs::path(DD_FIXTURES) / "example-type-families" / "input").string()}, ir, err), 0) << err.str();
  EXPECT_EQ(ir.str(), text(engine("type-families.ir.json")));
}

TEST_F(TestTypeFamilies, ChecksMapAndCollectionValuesAgainstTheBasesAndAnEnumsValues) {
  std::ostringstream out;
  std::ostringstream err;
  const int code =
      support::EngineCheck::run({engine("type-families.ir.json").string(), engine("type-families.instances.json").string()}, out, err);
  // its findings hold an error: dd check exits 1 after writing them, as ds check does (DS-963)
  EXPECT_EQ(code, 1) << err.str();
  EXPECT_EQ(out.str(), text(engine("type-families.findings.json")));
}
