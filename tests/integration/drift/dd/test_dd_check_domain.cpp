// dd check of a domain with no data (DS-1379, REQ-01786-1): every name its logic reads that does not exist, at its place, and
// the warnings of its concepts, which do not fail.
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

}  // namespace

TEST(TestDdCheckDomain, EveryUnknownNameIsToldAtItsPlaceAndFails) {
  int exit = 0;
  EXPECT_EQ(check("domain d {\n  entity order : static { attribute total: int }\n  diagnostic W-A : warning {\n    for order o\n    where o.totl > 1, o.nmae = \"x\"\n    message \"{o}\"\n  }\n"
                  "  diagnostic W-B : warning { for order o where o.lines > 1 message \"{o}\" }\n}\n", exit),
            "error: in.dd:3: diagnostic W-A where: d:order has no attribute, ref or inverse totl\n"
            "error: in.dd:3: diagnostic W-A where: d:order has no attribute, ref or inverse nmae\n"
            "error: in.dd:8: diagnostic W-B where: d:order has no attribute, ref or inverse lines\n");
  EXPECT_EQ(exit, 1);
  EXPECT_NE(check("domain d {\n  entity {\n}\n", exit).find("in.dd:2:"), std::string::npos);  // a refusal of dd read
  EXPECT_EQ(exit, 2);
}

TEST(TestDdCheckDomain, ANameADescendantHasIsTaken) {
  int exit = 1;
  EXPECT_EQ(check("domain d {\n  trait t { attribute n: int }\n  entity base : static { ref to -> base [0..*] inverse from }\n  entity order : base { trait t attribute total: int }\n"
                  "  diagnostic W-A : warning { for base b where b.total > 1, b.n > 1, count(b.from) > 0 message \"{b}\" }\n}\n", exit), "");
  EXPECT_EQ(exit, 0);
}

TEST(TestDdCheckDomain, TheWarningsOfTheConceptsDoNotFail) {
  int exit = 1;
  EXPECT_NE(check("domain d {\n  entity c : static concept { }\n}\n", exit).find("warning: in.dd:2: concept c breaks rule concept-has-a-meaning"), std::string::npos);
  EXPECT_EQ(exit, 0);
}

TEST(TestDdCheckDomain, DriftspecsDomainHasNothingWrong) {
  std::ostringstream out, err;
  EXPECT_EQ(Commands::run({"check", (fs::path(DD_DOMAINS) / "driftspec").string()}, out, err), 0);
  EXPECT_EQ(out.str() + err.str(), "");
}

// REQ-01795-1: dd check takes a domain alone; what its diagnostics find in instances, its generated code says
TEST(TestDdCheckDomain, InstancesAfterTheDomainAreRefused) {
  std::ostringstream out, err;
  EXPECT_EQ(Commands::run({"check", (fs::path(DD_DOMAINS) / "driftspec").string(), "instances.json"}, out, err), 2);
  EXPECT_EQ(out.str(), "");
  EXPECT_NE(err.str().find("no instances: what a domain's diagnostics find in its instances, its generated code says"), std::string::npos) << err.str();
}
