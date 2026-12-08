// The expression forms of DS-973 generated: the store generated from tests/fixtures/engine/forms/domain (its .dd,
// read at build time; one check per form: first where, split, unique, first of a list, if, members) finds what the
// engine finds there, byte for byte; an absent value (first where none passes, first of an empty list) drops the
// finding in both.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "dd_store.hpp"

namespace fs = std::filesystem;

class TestGeneratedExpressionForms : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_F(TestGeneratedExpressionForms, EachFormGeneratedFindsWhatTheEngineFindsByteForByte) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "forms";
  dd_generated::Store store;
  store.load(drift::dd::store::Ojson::parse(text(dir / "forms.instances.json")));
  store.check();
  EXPECT_EQ(store.document(), text(dir / "forms.findings.json"));
}
