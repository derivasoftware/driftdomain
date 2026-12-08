// dd check, end to end, on refs that name several kinds or any kind (DS-956): the domain read from its .dd files is
// the engine fixture's IR; checked, it gives the fixture's findings byte for byte (a kind outside the union refused
// naming every named kind, a bare name resolved across the named kinds' domains, a descendant accepted, an inverse
// over the union, any kind for *); a member read through the union that a named kind lacks is refused at load.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"

namespace fs = std::filesystem;

class TestRefsUnion : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  static fs::path engine(const std::string& name) { return fs::path(DD_ENGINE_FIXTURES) / name; }
};

TEST_F(TestRefsUnion, ReadsAUnionAndAnyKindFromTheDdFiles) {
  std::ostringstream ir;
  std::ostringstream err;
  ASSERT_EQ(drift::dd::Commands::run({"read", (fs::path(DD_FIXTURES) / "example-refs-union" / "input").string()}, ir, err), 0) << err.str();
  EXPECT_EQ(ir.str(), text(engine("refs-union.ir.json")));
}

TEST_F(TestRefsUnion, ChecksRefsNamingSeveralKindsOrAnyKind) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = drift::dd::Commands::run(
      {"check", engine("refs-union.ir.json").string(), engine("refs-union.instances.json").string()}, out, err);
  EXPECT_EQ(code, 0) << err.str();
  EXPECT_EQ(out.str(), text(engine("refs-union.findings.json")));
}

TEST_F(TestRefsUnion, RefusesAMemberReadThroughAUnionThatANamedKindLacks) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = drift::dd::Commands::run(
      {"check", engine("refused/union-member-missing.ir.json").string(), engine("empty.json").string()}, out, err);
  EXPECT_EQ(code, 2);
  EXPECT_EQ(err.str(), "dd: check W-ORDER-HEAVY: power is read through items, and shop:part has no power\n");
  EXPECT_EQ(out.str(), "");
}
