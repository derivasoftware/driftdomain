// A domain's diagnostics and severities (DS-1379, REQ-01784-1, REQ-01787-1): a code with its cases, in the language of the
// rules over the domain's instances; what is written wrong refused at its place.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::Reader;

namespace {

/// What dd check says of a domain written in in.dd, alone in a folder, and its exit.
std::string check(const std::string& text, int& out_exit) {
  const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
  const fs::path folder = fs::temp_directory_path() / (std::string("dd-") + test->test_suite_name() + "-" + test->name());
  fs::create_directories(folder);
  std::ofstream(folder / "in.dd", std::ios::binary) << text;
  std::ostringstream out, err;
  out_exit = Commands::run({"check", folder.string()}, out, err);
  fs::remove_all(folder);
  EXPECT_TRUE(out_exit == 2 || err.str().empty()) << err.str();
  return out_exit == 2 ? err.str() : out.str();
}

std::string fixture(const char* name) { return (fs::path(DD_ENGINE_FIXTURES).parent_path() / "diagnostics" / name).string(); }

Json json(const char* name) {
  std::ifstream in(fixture(name), std::ios::binary);
  return Json::parse(in);
}

/// The refusal of a domain whose one diagnostic, at in.dd:5, writes `body`.
std::string refused(const std::string& body) {
  int exit = 0;
  const std::string said = check("domain q {\n  entity o : static { ref l -> o [0..*] : names attribute n: int }\n  definition two(a, b) { if a l b }\n  definition loop(a) { if a l b, not loop(b) }\n"
                                 "  diagnostic W-X : warning \"x\" { for o x " + body + " message \"{x}\" }\n}\n", exit);
  EXPECT_NE(exit, 0) << body;
  return said;
}

}  // namespace

// findings.json and codes.json are what the same domain gave written with the code and check that diagnostic replaced
TEST(TestDdDiagnostics, ADomainWrittenWithDiagnosticsFindsWhatOneWithCodesAndChecksFinds) {
  std::ostringstream as_diagnostics, err;
  EXPECT_EQ(support::EngineCheck::run({fixture("new"), fixture("instances.dd")}, as_diagnostics, err), 1) << err.str();  // W-VIP fails
  EXPECT_EQ(Json::parse(as_diagnostics.str()), json("findings.json"));
  // and the same catalogue, a code of no case in it
  const Json now = Reader::document(Reader::files({fixture("new")}));
  EXPECT_EQ(now.at("domains")[0].at("codes"), json("codes.json"));
  EXPECT_EQ(now.at("domains")[0].at("codes").size(), 15u);
}

TEST(TestDdDiagnostics, ACodeDeclaredTwiceOrACaseOfNoneRefusesTheDomainAtItsPlace) {
  int exit = 0;
  const std::string open = "domain d {\n  entity o : static { }\n  diagnostic W-A : warning \"a\"\n";
  EXPECT_NE(check(open + "  diagnostic W-A : error \"b\"\n}\n", exit).find("in.dd:4:14: duplicate code W-A in domain d; first declared at "), std::string::npos);
  EXPECT_NE(check(open + "  diagnostic W-B { for o x message \"{x}\" }\n}\n", exit).find("in.dd:4:14: diagnostic W-B is declared nowhere in domain d"), std::string::npos);
  EXPECT_EQ(exit, 2);
  // what nothing binds, and what the domain does not have
  EXPECT_NE(refused("never y.n > 1").find("in.dd:5:48: diagnostic W-X reads a variable nothing binds"), std::string::npos) << refused("never y.n > 1");
  EXPECT_NE(refused("never not x l y").find("reads a variable nothing binds"), std::string::npos);  // a not binds nothing
  EXPECT_NE(refused("never x likes y").find("names the relation likes, which is no ref nor inverse of the domain"), std::string::npos);
  EXPECT_NE(refused("never x is thing").find("says is thing, which is no entity nor attribute of the domain"), std::string::npos);
  EXPECT_NE(refused("never x.m > 1").find("in.dd:5: diagnostic W-X: q:o has no attribute, ref or inverse m"), std::string::npos) << refused("never x.m > 1");
  // the clauses, each once and in their order
  EXPECT_NE(refused("never x.n > 1 where x.n > 2").find("W-X writes where after"), std::string::npos);
}

// check and code left the language (DS-1379): a .dd that writes one is told what to write, at the word, wherever the parser
// stopped; an instance of a kind called so, and any other error, are read as before
TEST(TestDdDiagnostics, ACheckOrACodeIsRefusedWithWhatToWriteInstead) {
  int exit = 0;
  const std::string open = "domain d {\n  entity o : static { }\n";
  EXPECT_NE(check(open + "  check W-A : warning {\n    for o x\n    never empty(x.l)\n    message \"{x}\"\n  }\n}\n", exit)
                .find("in.dd:3:3: check is no longer written: a diagnostic declares its code and its case, diagnostic W-A : warning "
                      "\"what it means\" { for ... holds or never ... message ... }\n"),
            std::string::npos);
  EXPECT_EQ(exit, 2);
  EXPECT_NE(check(open + "  code W-A : warning \"a\"\n}\n", exit)
                .find("in.dd:3:3: code is no longer written: a diagnostic declares its code and its case, diagnostic W-A : warning "
                      "\"what it means\"\n"),
            std::string::npos);
  EXPECT_NE(check(open + "  entity\n}\ncheck one { }\n", exit).find("syntax error"), std::string::npos);
}

TEST(TestDdDiagnostics, AListTakesAnEnumsValueBare) {
  int exit = 0;
  const auto of = [&exit](const std::string& list) {
    return check("domain d {\n  enum state { draft, review, done }\n  entity o : static { attribute s: state }\n"
                 "  diagnostic W-A : warning { for o x where x.s in " + list + " message \"{x}\" }\n}\n", exit);
  };
  EXPECT_EQ(of("[draft, \"review\"]"), "");
  EXPECT_EQ(exit, 0);
  EXPECT_NE(of("[drat]").find("in.dd:4:52: 'drat' in a list is no value of an enum of the domain; a text goes in quotes"), std::string::npos) << of("[drat]");
  EXPECT_EQ(exit, 2);
}

TEST(TestDdDiagnostics, ASeverityTheDomainDoesNotHaveRefusesItAtItsPlace) {
  int exit = 0;
  const std::string open = "domain d {\n  severity grave fails editor error\n  entity o : static { }\n";
  const std::string said = ": domain d has no severity error; it has grave";
  EXPECT_NE(check(open + "  diagnostic W-A : error \"a\"\n}\n", exit).find("in.dd:4:20" + said), std::string::npos);
  EXPECT_NE(check(open + "  rename E-SYNTAX as W-A : error\n}\n", exit).find("in.dd:4:28" + said), std::string::npos);
  EXPECT_EQ(exit, 2);
  EXPECT_EQ(check(open + "  diagnostic W-A : grave \"a\"\n}\n", exit), "");
}

TEST(TestDdDiagnostics, ADomainThatDeclaresNoSeverityHasThree) {
  int exit = 0;
  EXPECT_NE(check("domain d {\n  diagnostic W-A : note \"a\"\n}\n", exit).find("in.dd:2:20: domain d has no severity note; it has error, info, warning"), std::string::npos);
  EXPECT_FALSE(Reader::documentOf({{"in.dd", "domain d {\n  diagnostic W-A : info \"a\"\n}\n"}}).at("domains")[0].contains("severities"));
  const auto exitOf = [](const std::string& severity) {
    const fs::path folder = fs::temp_directory_path() / ("dd-three-" + severity);
    fs::create_directories(folder / "d");
    std::ofstream(folder / "d" / "in.dd", std::ios::binary) << "domain d {\n  entity o : static { }\n  diagnostic W-A : " + severity + " \"a\" { for o x message \"{x}\" }\n}\n";
    std::ofstream(folder / "i.dd", std::ios::binary) << "d:o one { }\n";
    std::ostringstream out, err;
    const int code = support::EngineCheck::run({(folder / "d").string(), (folder / "i.dd").string()}, out, err);
    fs::remove_all(folder);
    EXPECT_NE(out.str().find("W-A"), std::string::npos) << err.str();
    return code;
  };
  EXPECT_EQ(exitOf("error"), 1);
  EXPECT_EQ(exitOf("warning"), 0);
  EXPECT_EQ(exitOf("info"), 0);
}
