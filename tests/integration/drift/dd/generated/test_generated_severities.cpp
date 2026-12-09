// A domain's severity rows decide what a check does with its findings (DS-963), not their names: tests/fixtures/engine
// /severities/domain declares blocker (fails), error (does not fail) and open (kept apart). dd check and the command
// generated from that domain write the same document, byte for byte, the open findings under coverage, and exit 1
// exactly when a finding's severity fails, as ds check does.
#include <gtest/gtest.h>
#include <sys/wait.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

#include "drift/dd/Commands.hpp"

namespace fs = std::filesystem;

class TestGeneratedSeverities : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  /// The generated command over a case: what it writes, and its exit code.
  static std::pair<std::string, int> generated(const std::string& name) {
    const std::string command = std::string(DD_GENERATED_CHECK) + " " + (dir() / (name + ".instances.json")).string();
    std::string out;
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) return {"", -1};
    std::array<char, 4096> buffer{};
    std::size_t n = 0;
    while ((n = std::fread(buffer.data(), 1, buffer.size(), pipe)) > 0) out.append(buffer.data(), n);
    const int status = pclose(pipe);
    return {out, WIFEXITED(status) ? WEXITSTATUS(status) : -1};
  }

  /// dd check over a case: what it writes, and its exit code.
  static std::pair<std::string, int> engine(const std::string& name) {
    std::ostringstream out, err;
    const int code = drift::dd::Commands::run({"check", (dir() / "domain").string(), (dir() / (name + ".instances.json")).string()}, out, err);
    EXPECT_TRUE(err.str().empty()) << err.str();
    return {out.str(), code};
  }

  static fs::path dir() { return fs::path(DD_ENGINE_FIXTURES) / "severities"; }
};

TEST_F(TestGeneratedSeverities, AnErrorOfASeverityThatDoesNotFailExitsZeroAndAnOpenFindingIsKeptApart) {
  const auto [written, code] = engine("quiet");
  EXPECT_EQ(code, 0);  // E-ITEM-BIG is an error the domain does not make fail
  EXPECT_EQ(written, text(dir() / "quiet.findings.json"));  // O-ITEM-SMALL under coverage
  EXPECT_NE(written.find("\"coverage\": ["), std::string::npos);
  EXPECT_EQ(generated("quiet"), std::make_pair(written, code));
}

TEST_F(TestGeneratedSeverities, AFindingOfASeverityThatFailsExitsOneAfterWritingItsFindings) {
  const auto [written, code] = engine("blocked");
  EXPECT_EQ(code, 1);  // B-ITEM-HUGE alone: blocker fails, though its name is no error
  EXPECT_EQ(written, text(dir() / "blocked.findings.json"));
  EXPECT_EQ(generated("blocked"), std::make_pair(written, code));
}
