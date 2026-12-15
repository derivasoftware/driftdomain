// outside(x.a) generated (DS-1109): the store generated from tests/fixtures/engine/outside/domain keeps, for an
// attribute it refuses as not of its enum, the values the enum does not hold, and its checks over outside() find what
// the engine finds there, byte for byte.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "dd_store.hpp"

namespace fs = std::filesystem;

class TestGeneratedOutside : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_F(TestGeneratedOutside, AGeneratedCheckOverOutsideFindsWhatTheEngineFindsByteForByte) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "outside";
  dd_generated::Store store;
  store.load(drift::dd::store::Ojson::parse(text(dir / "outside.instances.json")));
  store.check();
  EXPECT_EQ(store.document(), text(dir / "outside.findings.json"));
}
