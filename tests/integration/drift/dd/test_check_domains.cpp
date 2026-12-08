// dd check, end to end: a domain read from its .dd files through driftcore, run on the PoC's proof instances, gives
// the PoC's parcels golden byte for byte; a domain that prints one code with two severities is refused (DS-598).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"

namespace fs = std::filesystem;

class TestCheckDomains : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_F(TestCheckDomains, ChecksADomainReadFromItsDdFilesAsThePocsEngine) {
  const fs::path proof = fs::path(DD_ENGINE_FIXTURES) / "proof";
  std::ostringstream out;
  std::ostringstream err;
  const int code = drift::dd::Commands::run(
      {"check", (fs::path(DD_FIXTURES) / "domain-parcels" / "input").string(), (proof / "parcels-proof.instances.json").string()}, out, err);
  EXPECT_EQ(code, 0) << err.str();
  EXPECT_EQ(out.str(), text(proof / "parcels.findings.json"));
}

TEST_F(TestCheckDomains, ChecksADomainDocumentAsThePocsEngine) {
  const fs::path proof = fs::path(DD_ENGINE_FIXTURES) / "proof";
  std::ostringstream ir;
  std::ostringstream err;
  ASSERT_EQ(drift::dd::Commands::run({"read", (fs::path(DD_FIXTURES) / "domain-parcels" / "input").string()}, ir, err), 0) << err.str();
  const fs::path written = fs::path(::testing::TempDir()) / "parcels.ir.json";
  std::ofstream(written, std::ios::binary) << ir.str();
  std::ostringstream out;
  EXPECT_EQ(drift::dd::Commands::run({"check", written.string(), (proof / "parcels-proof.instances.json").string()}, out, err), 0) << err.str();
  EXPECT_EQ(out.str(), text(proof / "parcels.findings.json"));
}

// the driftspec domain driftdomain keeps (domains/driftspec, DS-968) loads in the engine, not only in the reader: a
// form the reader takes and the engine refuses (DS-956's inverse on *) fails here, not later in DS-965's ds
TEST_F(TestCheckDomains, LoadsTheDriftspecDomainItKeeps) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = drift::dd::Commands::run(
      {"check", (fs::path(DD_DOMAINS) / "driftspec").string(), (fs::path(DD_ENGINE_FIXTURES) / "empty.json").string()}, out, err);
  EXPECT_EQ(code, 0) << err.str();
  EXPECT_EQ(err.str(), "");
}

class TestCheckDomainsRefuses : public TestCheckDomains {};

TEST_F(TestCheckDomainsRefuses, ACodePrintedWithTwoSeverities) {
  const fs::path dir(DD_ENGINE_FIXTURES);
  std::ostringstream out;
  std::ostringstream err;
  const int code = drift::dd::Commands::run(
      {"check", (dir / "refused" / "code-two-severities.ir.json").string(), (dir / "empty.json").string()}, out, err);
  EXPECT_EQ(code, 2);
  EXPECT_EQ(err.str(), "dd: code W-LEFT-BEHIND is declared warning and error\n");
  EXPECT_EQ(out.str(), "");
}
