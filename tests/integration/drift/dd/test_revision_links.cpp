// dd check, end to end, on names that carry a revision (DS-961), as ds reads links to artefacts. Over
// tests/fixtures/engine/revisions.*, read from tests/fixtures/reader/example-revisions: a link that is not a pinned name
// (its kind's name pattern, split by its revision) is E-REF-UNPINNED and relates nothing; a link to another revision
// than the highest loaded is W-REVISION-DRIFT and relates to the highest; a descendant's names carry its parent's
// revision; a pinned link to a base nothing loads is open. A kind that declares a revision without a name pattern is
// refused at load.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestRevisionLinks : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  static fs::path engine(const std::string& name) { return fs::path(DD_ENGINE_FIXTURES) / name; }
};

TEST_F(TestRevisionLinks, ReadsAKindsRevisionFromTheDdFiles) {
  std::ostringstream ir;
  std::ostringstream err;
  ASSERT_EQ(drift::dd::Commands::run({"read", (fs::path(DD_FIXTURES) / "example-revisions" / "input").string()}, ir, err), 0) << err.str();
  EXPECT_EQ(ir.str(), text(engine("revisions.ir.json")));
}

TEST_F(TestRevisionLinks, FindsUnpinnedAndDriftedLinksAndRelatesADriftedOneToTheHighestRevision) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = support::EngineCheck::run({engine("revisions.ir.json").string(), engine("revisions.instances.json").string()}, out, err);
  // its findings hold an error: dd check exits 1 after writing them, as ds check does (DS-963)
  EXPECT_EQ(code, 1) << err.str();
  EXPECT_EQ(out.str(), text(engine("revisions.findings.json")));
}

TEST_F(TestRevisionLinks, RefusesARevisionWithoutANamePattern) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(support::EngineCheck::run({engine("refused/revision-no-pattern.ir.json").string(), engine("empty.json").string()}, out, err), 2);
  EXPECT_EQ(err.str(), "dd: entity spec:requirement: its names carry a revision, so it says what they look like with name matches\n");
}
