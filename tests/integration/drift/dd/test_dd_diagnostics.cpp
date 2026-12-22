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

/// The refusal of a domain whose one diagnostic, at in.dd:5, writes `body`.
std::string refused(const std::string& body) {
  int exit = 0;
  const std::string said = check("domain q {\n  entity o : static { ref l -> o [0..*] : names attribute n: int }\n  definition two(a, b) { if a l b }\n  definition loop(a) { if a l b, not loop(b) }\n"
                                 "  diagnostic W-X : warning \"x\" { for o x " + body + " message \"{x}\" }\n}\n", exit);
  EXPECT_NE(exit, 0) << body;
  return said;
}

}  // namespace

TEST(TestDdDiagnostics, ADomainWrittenWithDiagnosticsFindsWhatOneWithCodesAndChecksFinds) {
  std::ostringstream as_diagnostics, as_checks, err;
  EXPECT_EQ(Commands::run({"check", fixture("new"), fixture("instances.dd")}, as_diagnostics, err), 1) << err.str();  // W-VIP fails
  EXPECT_EQ(Commands::run({"check", fixture("old"), fixture("instances.dd")}, as_checks, err), 1) << err.str();
  EXPECT_EQ(as_diagnostics.str(), as_checks.str());
  // and the same catalogue, a code of no case in it
  const Json now = Reader::document(Reader::files({fixture("new")}));
  const Json before = Reader::document(Reader::files({fixture("old")}));
  EXPECT_EQ(now.at("domains")[0].at("codes"), before.at("domains")[0].at("codes"));
  EXPECT_EQ(now.at("domains")[0].at("codes").size(), 15u);
}

TEST(TestDdDiagnostics, ACodeDeclaredTwiceOrACaseOfNoneRefusesTheDomainAtItsPlace) {
  int exit = 0;
  const std::string open = "domain d {\n  entity o : static { }\n  diagnostic W-A : warning \"a\"\n";
  EXPECT_NE(check(open + "  diagnostic W-A : error \"b\"\n}\n", exit).find("in.dd:4:14: duplicate code W-A in domain d; first declared at "), std::string::npos);
  EXPECT_NE(check(open + "  code W-A : error \"b\"\n}\n", exit).find("in.dd:4:8: duplicate code W-A in domain d"), std::string::npos);
  EXPECT_NE(check(open + "  diagnostic W-B { for o x message \"{x}\" }\n}\n", exit).find("in.dd:4:14: diagnostic W-B is declared nowhere in domain d"), std::string::npos);
  EXPECT_EQ(exit, 2);
  // the clauses, each once and in their order
  EXPECT_NE(refused("never x.n > 1 where x.n > 2").find("W-X writes where after"), std::string::npos);
}

TEST(TestDdDiagnostics, WhatNothingBindsOrTheDomainDoesNotHaveIsToldAtItsPlace) {
  EXPECT_NE(refused("never y.n > 1").find("in.dd:5:48: diagnostic W-X reads a variable nothing binds"), std::string::npos) << refused("never y.n > 1");
  EXPECT_NE(refused("never not x l y").find("reads a variable nothing binds"), std::string::npos);  // a not binds nothing
  EXPECT_NE(refused("never x likes y").find("names the relation likes, which is no ref nor inverse of the domain"), std::string::npos);
  EXPECT_NE(refused("never x is thing").find("says is thing, which is no entity nor attribute of the domain"), std::string::npos);
  EXPECT_NE(refused("never x.m > 1").find("in.dd:5: check W-X: q:o has no attribute, ref or inverse m"), std::string::npos) << refused("never x.m > 1");
}

TEST(TestDdDiagnostics, ASeverityTheDomainDoesNotHaveRefusesItAtItsPlace) {
  int exit = 0;
  const std::string open = "domain d {\n  severity grave fails editor error\n  entity o : static { }\n";
  const std::string said = ": domain d has no severity error; it has grave";
  EXPECT_NE(check(open + "  diagnostic W-A : error \"a\"\n}\n", exit).find("in.dd:4:20" + said), std::string::npos);
  EXPECT_NE(check(open + "  code W-A : error \"a\"\n}\n", exit).find("in.dd:4:14" + said), std::string::npos);
  EXPECT_NE(check(open + "  check W-A : error { for o x message \"{x}\" }\n}\n", exit).find("in.dd:4:15" + said), std::string::npos);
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
    const int code = Commands::run({"check", (folder / "d").string(), (folder / "i.dd").string()}, out, err);
    fs::remove_all(folder);
    EXPECT_NE(out.str().find("W-A"), std::string::npos) << err.str();
    return code;
  };
  EXPECT_EQ(exitOf("error"), 1);
  EXPECT_EQ(exitOf("warning"), 0);
  EXPECT_EQ(exitOf("info"), 0);
}
