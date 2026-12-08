// An abstract kind generated (DS-974): the store generated from tests/fixtures/engine/abstract/domain (its .dd, read at
// build time) loads an instance of a kind derived from it and finds what the engine finds, and refuses an instance of
// the abstract kind with the engine's message; its dd_check exits 2 on it, as dd check does.
#include <gtest/gtest.h>
#include <sys/wait.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "dd_store.hpp"

namespace fs = std::filesystem;

class TestGeneratedAbstract : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_F(TestGeneratedAbstract, RefusesAnInstanceOfAnAbstractKindAndLoadsOneOfAKindDerivedFromIt) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "abstract";
  dd_generated::Store derived;
  derived.load(drift::dd::store::Ojson::parse(text(dir / "derived.instances.json")));
  derived.check();
  EXPECT_EQ(derived.document(), text(dir / "derived.findings.json"));
  dd_generated::Store refused;
  try {
    refused.load(drift::dd::store::Ojson::parse(text(dir / "abstract.instances.json")));
    FAIL() << "an instance of an abstract kind was loaded";
  } catch (const std::runtime_error& error) {
    EXPECT_STREQ(error.what(), "instance loose is of shapes:box, which is abstract: an instance is of a kind derived from it");
  }
}

TEST_F(TestGeneratedAbstract, ItsCommandExitsTwoOnAnInstanceOfAnAbstractKindSayingWhy) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "abstract";
  const std::string command = std::string(DD_GENERATED_CHECK) + " " + (dir / "abstract.instances.json").string() + " 2>&1";
  std::string out;
  FILE* pipe = popen(command.c_str(), "r");
  ASSERT_NE(pipe, nullptr) << "cannot run " << command;
  std::array<char, 4096> buffer{};
  std::size_t n = 0;
  while ((n = std::fread(buffer.data(), 1, buffer.size(), pipe)) > 0) out.append(buffer.data(), n);
  const int status = pclose(pipe);
  EXPECT_EQ(WEXITSTATUS(status), 2);
  EXPECT_EQ(out, "dd_check: instance loose is of shapes:box, which is abstract: an instance is of a kind derived from it\n");
}

