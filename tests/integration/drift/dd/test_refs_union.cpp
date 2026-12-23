// dd check, end to end, on refs that name several kinds or any kind (DS-956): the domain read from its .dd files is
// the engine fixture's IR; checked, it gives the fixture's findings byte for byte (a kind outside the union refused
// naming every named kind, a bare name resolved across the named kinds' domains, a descendant accepted, an inverse
// over the union, any kind for *, an open named kind taking only its own domain's unloaded kinds); refused at load: a
// member read through the union that a named kind lacks or that the named kinds type differently, a member read
// through *, and an inverse on a ref to any kind.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "support/EngineCheck.hpp"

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

// refs-union.findings.json re-recorded for DS-1004 (the Owner's rule 3): F1 of far:thing and A1 of away:thing are of
// domains not loaded, an external dependency, no longer E-KIND-UNKNOWN; the two domains are listed in not_read, first
// named first. The PoC gave the two errors; every other finding is as it was, byte for byte.
TEST_F(TestRefsUnion, ChecksRefsNamingSeveralKindsOrAnyKind) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = support::EngineCheck::run(
      {engine("refs-union.ir.json").string(), engine("refs-union.instances.json").string()}, out, err);
  // its findings hold an error: dd check exits 1 after writing them, as ds check does (DS-963)
  EXPECT_EQ(code, 1) << err.str();
  EXPECT_EQ(out.str(), text(engine("refs-union.findings.json")));
}

TEST_F(TestRefsUnion, RefusesAMemberReadThroughAUnionThatANamedKindLacks) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = support::EngineCheck::run(
      {engine("refused/union-member-missing.ir.json").string(), engine("empty.json").string()}, out, err);
  EXPECT_EQ(code, 2);
  EXPECT_EQ(err.str(), "dd: diagnostic W-ORDER-HEAVY: power is read through items, and shop:part has no power\n");
  EXPECT_EQ(out.str(), "");
}

TEST_F(TestRefsUnion, RefusesAMemberReadThroughAUnionWhoseKindsTypeItDifferently) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(support::EngineCheck::run({engine("refused/union-member-types.ir.json").string(), engine("empty.json").string()}, out, err), 2);
  EXPECT_EQ(err.str(),
            "dd: diagnostic W-ORDER-HEAVY: weight is read through items, whose kinds give it different types: shop:part gives a number, "
            "shop:tool gives text\n");
}

TEST_F(TestRefsUnion, RefusesAMemberReadThroughARefToAnyKind) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(support::EngineCheck::run({engine("refused/any-kind-member.ir.json").string(), engine("empty.json").string()}, out, err), 2);
  EXPECT_EQ(err.str(), "dd: diagnostic W-ORDER-HEAVY: weight is read through about, which names any kind: there is no kind to read it against\n");
}

TEST_F(TestRefsUnion, RefusesAnInverseOnARefToAnyKind) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(support::EngineCheck::run({engine("refused/any-kind-inverse.ir.json").string(), engine("empty.json").string()}, out, err), 2);
  EXPECT_EQ(err.str(), "dd: entity shop:order: ref about names any kind, so it has no inverse about-of\n");
}
