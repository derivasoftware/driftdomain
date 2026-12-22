// A generated domain's command, <target>_check, prints over an instance document the findings document its store
// writes through the runtime (drift::dd::store): the engine's, byte for byte (DS-966). DD_GENERATED_CHECK is the
// command built for the parcels domain read from its .dd, DD_GENERATED_PROOF the folder of the parcels proof.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "support/Shell.hpp"

namespace fs = std::filesystem;

class TestGeneratedCommand : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_F(TestGeneratedCommand, PrintsTheEnginesFindingsDocumentThroughTheRuntime) {
  const fs::path proof(DD_GENERATED_PROOF);
  const auto [out, status] = Shell::run("\"" DD_GENERATED_CHECK "\" \"" + (proof / "parcels-proof.instances.json").string() + "\"");
  EXPECT_EQ(status, 1);  // its findings hold an error: exit 1 after writing them, as dd check (DS-963)
  EXPECT_EQ(out, text(proof / "parcels.findings.json"));
}

TEST_F(TestGeneratedCommand, RefusesADocumentItCannotRead) {
  const auto [out, status] = Shell::run(std::string("\"" DD_GENERATED_CHECK "\" /nonexistent/instances.json 2>") + Shell::kNowhere);
  EXPECT_NE(status, 0);
  EXPECT_TRUE(out.empty());
}
