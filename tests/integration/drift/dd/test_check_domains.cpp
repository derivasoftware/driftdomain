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

// W-LANGUAGE-UNKNOWN in the driftspec domain judges a box's language as ds does (DS-973): language/shop.ds through
// ds check gave these findings, the same boxes as instances through dd check give them word for word: two languages,
// no language's name, three misspellings each of the first near name in the enum's order; nothing for one language
// said twice, a version after a known name, a stem under three letters, a name near nothing, or a held value
class TestLanguageCheck : public TestCheckDomains {};

TEST_F(TestLanguageCheck, JudgesABoxsWrittenLanguageAsDsWordForWord) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "language";
  std::ostringstream out;
  std::ostringstream err;
  const int code = drift::dd::Commands::run(
      {"check", (fs::path(DD_DOMAINS) / "driftspec").string(), (dir / "language.instances.json").string()}, out, err);
  EXPECT_EQ(code, 0) << err.str();
  EXPECT_EQ(out.str(), text(dir / "language.findings.json"));
}

// The driftspec domain over a document on which each of its 20 checks fires, one instance beside each that it does not
// (DS-964 review): dd check gives the findings the generated domain is held to (test_generated_driftspec_spec)
TEST_F(TestCheckDomains, ChecksTheDriftspecDomainsSpecDocumentAsItsGoldenSays) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "driftspec";
  std::ostringstream out;
  std::ostringstream err;
  const int code = drift::dd::Commands::run(
      {"check", (fs::path(DD_DOMAINS) / "driftspec").string(), (dir / "spec.instances.json").string()}, out, err);
  EXPECT_EQ(code, 0) << err.str();
  EXPECT_EQ(out.str(), text(dir / "spec.findings.json"));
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

// an instance of an abstract kind is refused when the instances are loaded, naming it and its kind; one of a kind
// derived from it loads and is checked (DS-974)
TEST_F(TestCheckDomainsRefuses, AnInstanceOfAnAbstractKindButNotOneOfAKindDerivedFromIt) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "abstract";
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(drift::dd::Commands::run({"check", (dir / "domain").string(), (dir / "derived.instances.json").string()}, out, err), 0)
      << err.str();
  std::ostringstream refusedOut;
  std::ostringstream refusedErr;
  EXPECT_EQ(drift::dd::Commands::run({"check", (dir / "domain").string(), (dir / "abstract.instances.json").string()}, refusedOut,
                                     refusedErr),
            2);
  EXPECT_EQ(refusedErr.str(), "dd: instance loose is of shapes:box, which is abstract: an instance is of a kind derived from it\n");
  EXPECT_EQ(refusedOut.str(), "");
}


// A check that reads an attribute through no variable of its for (`n`, not `r.n`): dd check does not read instance -1;
// the name reads as absent, so those checks give nothing, and the check beside them still fires (DS-987).
TEST_F(TestCheckDomains, ReadsANameNoVariableBindsInACheckAsAbsent) {
  const fs::path dir = fs::path(::testing::TempDir()) / "dd-bare-attribute";
  fs::create_directories(dir / "d");
  std::ofstream(dir / "d" / "d.dd") << "domain d {\n  entity req \"a requirement\" {\n    attribute n: int? \"a number\"\n  }\n"
                                       "  check W-BARE : warning {\n    for req r\n    never n > 1\n    message \"{r} bare\"\n  }\n"
                                       "  check W-BARE-WRITTEN : warning {\n    for req r\n    never written(n)\n    message \"{r} bare written\"\n  }\n"
                                       "  check W-BOUND : warning {\n    for req r\n    never r.n > 1\n    message \"{r} bound\"\n  }\n}\n";
  std::ofstream(dir / "i.json")
      << R"({"ir": "dd-ir/0", "workspace": "t", "instances": [{"kind": "d:req", "name": "R1", "attributes": {"n": 2}}]})";
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(drift::dd::Commands::run({"check", (dir / "d").string(), (dir / "i.json").string()}, out, err), 0) << err.str();
  EXPECT_NE(out.str().find("W-BOUND"), std::string::npos) << out.str() << err.str();
  EXPECT_EQ(out.str().find("W-BARE"), std::string::npos) << out.str();
}
