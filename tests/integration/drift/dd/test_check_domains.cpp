// dd check, end to end: a domain read from its .dd files through driftcore, run on the PoC's proof instances, gives
// the PoC's parcels golden byte for byte; a domain that prints one code with two severities is refused (DS-598).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "drift/dd/Commands.hpp"
#include "support/EngineCheck.hpp"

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
  const int code = support::EngineCheck::run(
      {(fs::path(DD_FIXTURES) / "domain-parcels" / "input").string(), (proof / "parcels-proof.instances.json").string()}, out, err);
  // its findings hold an error: dd check exits 1 after writing them, as ds check does (DS-963)
  EXPECT_EQ(code, 1) << err.str();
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
  EXPECT_EQ(support::EngineCheck::run({written.string(), (proof / "parcels-proof.instances.json").string()}, out, err), 1) << err.str();
  EXPECT_EQ(out.str(), text(proof / "parcels.findings.json"));
}

// the driftspec domain (driftspec's domains/driftspec at driftspec.pin, DS-968, DS-1190) loads in the engine, not only in the reader: a
// form the reader takes and the engine refuses (DS-956's inverse on *) fails here, not later in DS-965's ds
TEST_F(TestCheckDomains, LoadsTheDriftspecDomainItKeeps) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = support::EngineCheck::run(
      {(fs::path(DD_DOMAINS) / "driftspec").string(), (fs::path(DD_ENGINE_FIXTURES) / "empty.json").string()}, out, err);
  EXPECT_EQ(code, 0) << err.str();
  EXPECT_EQ(err.str(), "");
}

// the driftspec domain takes every diagram kind and every extra ds takes (DS-1129): a diagram of each kind, one that
// shows every extra, none refused; one diagram of a kind and an extra ds takes neither of, refused on both
TEST_F(TestCheckDomains, TakesEveryDiagramKindAndExtraDsTakes) {
  const std::vector<std::string> kinds{"class", "sequence", "state", "table", "requirement", "interface",
                                       "tour",  "walkthrough", "calls", "calltree", "callers"};
  const nlohmann::json extras = {"ownership", "multiplicity", "operators",     "notes",  "requirements",
                                 "derived-stereotypes", "design", "verifications", "stacks", "rules"};
  nlohmann::json instances = nlohmann::json::array();
  for (const auto& kind : kinds)
    instances.push_back({{"kind", "driftspec:views.diagram"}, {"name", "D_" + kind}, {"attributes", {{"kind", kind}}}});
  instances.push_back({{"kind", "driftspec:views.diagram"}, {"name", "D_extras"}, {"attributes", {{"kind", "class"}, {"show", extras}}}});
  instances.push_back({{"kind", "driftspec:views.diagram"}, {"name", "D_stray"}, {"attributes", {{"kind", "clas"}, {"show", {"colours"}}}}});
  const fs::path file = fs::path(::testing::TempDir()) / "dd-diagram-values.json";
  std::ofstream(file) << nlohmann::json{{"ir", "dd-ir/0"}, {"workspace", "t"}, {"instances", instances}}.dump();
  std::ostringstream out;
  std::ostringstream err;
  support::EngineCheck::run({(fs::path(DD_DOMAINS) / "driftspec").string(), file.string()}, out, err);
  std::vector<std::string> refused;
  const nlohmann::json said = nlohmann::json::parse(out.str());  // kept: a range over a temporary's member dangles
  for (const auto& f : said.at("findings"))
    if (f.at("code").get<std::string>() == "E-ATTR-TYPE") refused.push_back(f.at("message").get<std::string>());
  EXPECT_EQ(refused, (std::vector<std::string>{"D_stray.kind is not a views.diagram-kind", "D_stray.show is not a set<views.extra>"}))
      << out.str() << err.str();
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
  const int code = support::EngineCheck::run(
      {(fs::path(DD_DOMAINS) / "driftspec").string(), (dir / "language.instances.json").string()}, out, err);
  EXPECT_EQ(code, 0) << err.str();
  EXPECT_EQ(out.str(), text(dir / "language.findings.json"));
}

// The driftspec domain over a document on which each of its 20 checks fires, one instance beside each that it does not
// (DS-964 review): dd check gives the findings the generated domain is held to (test_generated_driftspec_spec)
TEST_F(TestCheckDomains, ChecksTheDriftspecDomainsSpecDocumentAsItsGoldenSays) {
  const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "driftspec";
  std::ostringstream out;
  std::ostringstream err;
  const int code = support::EngineCheck::run(
      {(fs::path(DD_DOMAINS) / "driftspec").string(), (dir / "spec.instances.json").string()}, out, err);
  // its findings hold an error: dd check exits 1 after writing them, as ds check does (DS-963)
  EXPECT_EQ(code, 1) << err.str();
  EXPECT_EQ(out.str(), text(dir / "spec.findings.json"));
}

class TestCheckDomainsRefuses : public TestCheckDomains {};

TEST_F(TestCheckDomainsRefuses, ACodePrintedWithTwoSeverities) {
  const fs::path dir(DD_ENGINE_FIXTURES);
  std::ostringstream out;
  std::ostringstream err;
  const int code = support::EngineCheck::run(
      {(dir / "refused" / "code-two-severities.ir.json").string(), (dir / "empty.json").string()}, out, err);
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
  EXPECT_EQ(support::EngineCheck::run({(dir / "domain").string(), (dir / "derived.instances.json").string()}, out, err), 0)
      << err.str();
  std::ostringstream refusedOut;
  std::ostringstream refusedErr;
  EXPECT_EQ(support::EngineCheck::run({(dir / "domain").string(), (dir / "abstract.instances.json").string()}, refusedOut,
                                     refusedErr),
            2);
  EXPECT_EQ(refusedErr.str(), "dd: instance loose is of shapes:box, which is abstract: an instance is of a kind derived from it\n");
  EXPECT_EQ(refusedOut.str(), "");
}


// A check that reads an attribute through no variable of its for (`m`, not `r.m`) has no instance to read it from. From
// its .dd files, dd read refuses it at its place (DS-1001); a domain document written elsewhere is not read through
// that reader, so dd check reads the name as absent there: those checks give nothing, and the check beside them still
// fires, instead of reading instance -1 (DS-987).
TEST_F(TestCheckDomains, ReadsANameNoVariableBindsInADiagnosticAsAbsent) {
  const fs::path dir = fs::path(::testing::TempDir()) / "dd-bare-attribute";
  fs::create_directories(dir / "d");
  std::ofstream(dir / "d" / "d.dd") << "domain d {\n  entity req \"a requirement\" {\n    attribute n: int? \"a number\"\n"
                                       "    attribute m: int? \"another\"\n  }\n"
                                       "  diagnostic W-BARE : warning {\n    for req r\n    never r.m > 1\n    message \"{r} bare\"\n  }\n"
                                       "  diagnostic W-BARE-WRITTEN : warning {\n    for req r\n    never written(r.m)\n    message \"{r} bare written\"\n  }\n"
                                       "  diagnostic W-BOUND : warning {\n    for req r\n    never r.n > 1\n    message \"{r} bound\"\n  }\n}\n";
  std::ostringstream read;
  std::ostringstream readErr;
  ASSERT_EQ(drift::dd::Commands::run({"read", (dir / "d").string()}, read, readErr), 0) << readErr.str();
  std::string document = nlohmann::json::parse(read.str()).dump();
  for (std::size_t at = document.find(R"(["r","m"])"); at != std::string::npos; at = document.find(R"(["r","m"])"))
    document.replace(at, 9, R"(["m"])");  // what no .dd reads to: the bare name
  std::ofstream(dir / "d.json") << document;
  std::ofstream(dir / "i.json")
      << R"({"ir": "dd-ir/0", "workspace": "t", "instances": [{"kind": "d:req", "name": "R1", "attributes": {"n": 2, "m": 2}}]})";
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(support::EngineCheck::run({(dir / "d.json").string(), (dir / "i.json").string()}, out, err), 0) << err.str();
  EXPECT_NE(out.str().find("W-BOUND"), std::string::npos) << out.str() << err.str();
  EXPECT_EQ(out.str().find("W-BARE"), std::string::npos) << out.str();
}

// The same check written in a .dd file: dd read refuses it at the name's file, line and column, saying how to read it
// (DS-1001); a bare name in a quantifier's where is refused alike, every one said at once, and an enum named to
// members() is not.
TEST_F(TestCheckDomains, RefusesADiagnosticThatReadsAnAttributeThroughNoVariable) {
  const fs::path dir = fs::path(::testing::TempDir()) / "dd-bare-refused";
  const std::string head = "domain d {\n  enum level { low, high }\n  entity req \"a requirement\" {\n    attribute n: int? \"a number\"\n"
                           "    attribute l: level = low \"a level\"\n    ref parts -> req [0..*]\n  }\n";
  const auto refused = [&](const std::string& name, const std::string& check) {
    fs::create_directories(dir / name);
    std::ofstream(dir / name / "d.dd") << head << check << "}\n";
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(drift::dd::Commands::run({"read", (dir / name).string()}, out, err), 1) << name;
    return err.str();
  };
  EXPECT_EQ(refused("bare", "  diagnostic W-BARE : warning {\n    for req r\n    values { v: n > 1 }\n    message \"{r}\"\n  }\n"),
            (dir / "bare" / "d.dd").generic_string() +
                ":10:17: 'n' is an attribute or ref, which no variable here binds: a diagnostic has no instance of its own, so read it "
                "through one (r.n)\n");
  EXPECT_NE(refused("member", "  diagnostic W-BARE : warning {\n    for req r\n    values { v: parts.n > 1 }\n    message \"{r}\"\n  }\n")
                .find(":10:17: 'parts' is an attribute or ref"),
            std::string::npos);
  EXPECT_NE(refused("inner", "  diagnostic W-BARE : warning {\n    for req r\n    values { v: any(p in r.parts where n > 1) }\n    message \"{r}\"\n  }\n")
                .find(":10:40: 'n' is an attribute or ref"),
            std::string::npos);
  // every one at once, in the order read, one a line
  EXPECT_EQ(refused("every", "  diagnostic W-BARE : warning {\n    for req r\n    values { v: n > 1 or l == high }\n    message \"{r}\"\n  }\n"
                             "  diagnostic W-INNER : warning {\n    for req r\n    values { v: any(p in r.parts where n > 1) }\n    message \"{r}\"\n  }\n"),
            (dir / "every" / "d.dd").generic_string() + ":10:17: 'n' is an attribute or ref, which no variable here binds: a diagnostic has no " +
                "instance of its own, so read it through one (r.n)\n" + (dir / "every" / "d.dd").generic_string() +
                ":10:26: 'l' is an attribute or ref, which no variable here binds: a diagnostic has no instance of its own, so read it " +
                "through one (r.l)\n" + (dir / "every" / "d.dd").generic_string() + ":15:40: 'n' is an attribute or ref, which no variable here binds: a diagnostic has no instance of its own, so read it " +
                "through one (r.n)\n");
  fs::create_directories(dir / "enum");
  std::ofstream(dir / "enum" / "d.dd") << head
                                       << "  diagnostic W-LEVEL : warning {\n    for req r\n    never not r.l in members(level), r.l = high\n"
                                          "    message \"{r}\"\n  }\n}\n";
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(drift::dd::Commands::run({"read", (dir / "enum").string()}, out, err), 0) << err.str();
}
