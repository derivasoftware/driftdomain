// outside(x.a) through dd check end to end (DS-1109): tests/fixtures/engine/outside gives a status and a set of
// statuses over four items; a writes values the enum does not hold, b values it holds, c an empty status, d nothing.
#include <gtest/gtest.h>

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestOutsideChecks : public ::testing::Test {
 public:
  /// dd check over the fixture: its exit and each finding as "code: message", in the order written.
  static std::vector<std::string> checked(int& exit) {
    const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "outside";
    std::ostringstream out;
    std::ostringstream err;
    exit = support::EngineCheck::run({(dir / "domain").string(), (dir / "outside.instances.json").string()}, out, err);
    const drift::dd::Json written = drift::dd::Json::parse(out.str());
    std::vector<std::string> found;
    for (const auto& f : written.at("findings"))
      found.push_back(f.at("code").get<std::string>() + ": " + f.at("message").get<std::string>());
    return found;
  }
};

TEST_F(TestOutsideChecks, ACheckOverOutsideSaysEachValueTheEnumDoesNotHoldAndNothingForAHeldEmptyOrUnwrittenOne) {
  // a's status and each stray mark said, gone once though written twice (outside() says each once, DS-1163); b, c and
  // d said nothing by the checks; the refused attributes still E-ATTR-TYPE, an empty status too (ruling A, DS-1109)
  int exit = 0;
  EXPECT_EQ(checked(exit), (std::vector<std::string>{"E-ATTR-TYPE: a.marks is not a set<status>",
                                                     "E-ATTR-TYPE: a.status is not a status",
                                                     "W-MARKS-OUTSIDE: a marks gone",
                                                     "W-MARKS-OUTSIDE: a marks lost",
                                                     "W-STATUS-OUTSIDE: a has status: aproved, which is none of draft, approved",
                                                     "E-ATTR-TYPE: c.status is not a status"}));
  EXPECT_EQ(exit, 1);  // E-ATTR-TYPE is an error
}
