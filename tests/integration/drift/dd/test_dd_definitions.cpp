// definition (DS-1379, REQ-01788-1): a relation derived from others, applied by the rules of the design and by the
// diagnostics of its instances.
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

TEST(TestDdDefinitions, ARuleAppliesOneOverTheDesign) {
  int exit = 0;
  const std::string domain = R"dd(domain shop {
  tag test "what the tests write"
  entity testcase : static { tags test }
  entity suite : static { ref holds -> testcase [0..*] }
  entity requirement : static { ref by -> suite [0..*] ref own -> requirement [0..*] }
  entity plain : static { ref own -> plain [0..*] }
  definition reaches(a, b) {
    title: Following refs, a comes to b
    if a items r, r target b
    if a items r, r target m, reaches(m, b)
  }
)dd";
  EXPECT_EQ(check(domain + "  rule far { for entity e never reaches(e, x), x tagged test }\n}\n", exit),
            "error: in.dd:4: entity suite breaks rule far (x = testcase)\nerror: in.dd:5: entity requirement breaks rule far (x = testcase)\n");
  EXPECT_EQ(exit, 1);
  EXPECT_EQ(check(domain + "  rule near { for entity e where not reaches(e, testcase) holds e = plain, not reaches(e, suite) }\n}\n", exit),
            "error: in.dd:3: entity testcase breaks rule near\n");
}

TEST(TestDdDefinitions, ADiagnosticAppliesOneOverTheInstances) {
  const Json read = Reader::document(Reader::files({(fs::path(DD_ENGINE_FIXTURES).parent_path() / "diagnostics" / "new").string()}));
  std::vector<std::string> names;
  for (const Json& p : read.at("domains")[0].at("predicates")) names.push_back(p.at("name").get<std::string>());
  EXPECT_EQ(names, (std::vector<std::string>{"follows", "settled"}));
  // what they find is held to the checks written by hand in test_dd_diagnostics; one over two kinds is read for each
  const Json two = Reader::documentOf({{"in.dd", "domain d {\n  entity a : static { ref to -> b [0..*] }\n  entity b : static { ref to -> a [0..*] }\n"
                                                 "  definition linked(x, y) { if x to y }\n"
                                                 "  diagnostic W-A : warning \"a\" {\n    for a x, b y\n    where linked(x, y), linked(y, x)\n    message \"{x}\"\n  }\n}\n"}});
  EXPECT_EQ(two.at("domains")[0].at("predicates").size(), 2u);
}

TEST(TestDdDefinitions, EachErrorIsToldAtItsPlace) {
  int exit = 0;
  const std::string open = "domain d {\n  entity o : static { ref l -> o [0..*] }\n  definition two(a, b) { if a l b }\n  definition loop(a) { if a l b, not loop(b) }\n"
                           "  definition loose(a) { if b l a }\n  definition far(a, b) { if a base b, two(a) }\n";
  const auto told = [&](const std::string& last) { return check(open + "  " + last + "\n}\n", exit); };
  EXPECT_NE(told("diagnostic W-A : warning \"a\" { for o x never two(x) message \"{x}\" }").find("in.dd:7:48: diagnostic W-A applies two to 1 arguments; it takes 2"), std::string::npos);
  EXPECT_NE(told("diagnostic W-A : warning \"a\" { for o x never loop(x) message \"{x}\" }").find("in.dd:4:3: definition loop negates itself"), std::string::npos);
  EXPECT_NE(told("diagnostic W-A : warning \"a\" { for o x never loose(x) message \"{x}\" }").find("in.dd:5:28: definition loose reads a variable nothing binds"), std::string::npos);
  EXPECT_EQ(exit, 2);
  EXPECT_NE(told("rule r { for entity e never far(e, x) }").find("in.dd:6: definition far applies two to 1 arguments; it takes 2"), std::string::npos);
  EXPECT_NE(told("rule r { for entity e never nosuch(e) }").find("in.dd:7: rule r applies 'nosuch', which no definition in scope declares"), std::string::npos);
  EXPECT_EQ(exit, 1);
  // each plane reads its own: a ref of the domain is no relation of the design, nor one of the design a ref
  EXPECT_NE(told("rule r { for entity e never two(e, x) }").find("in.dd:3: definition two names the relation 'l'"), std::string::npos) << told("rule r { for entity e never two(e, x) }");
  EXPECT_NE(told("diagnostic W-A : warning \"a\" { for o x, o y never far(x, y) message \"{x}\" }").find("in.dd:6:29: definition far names the relation base"), std::string::npos);
}
