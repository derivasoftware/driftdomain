// Derived refs, end to end (DS-1084, the Owner's decision 3 of 2026-12-11: derived marks are declared in .dd): a ref
// marked derived, after its base or with none, is a derived relation kind in dd facts and every other ref a written
// one; a domain that names a ref or a base derived is refused.
#include <gtest/gtest.h>

#include <map>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"

using drift::dd::Commands;
using drift::dd::Json;

class TestDerivedRefs : public ::testing::Test {
 public:
  static int facts(const std::string& dd, std::string& out_text, std::string& out_error) {
    Json file = Json::array();
    file.push_back("m.dd");
    file.push_back(dd);
    Json given = Json::object();
    given["domain"] = Json::array();
    given["domain"].push_back(file);
    std::istringstream in(given.dump());
    std::ostringstream out;
    std::ostringstream err;
    const int code = Commands::run({"facts", "--stdin"}, in, out, err);
    out_text = out.str();
    out_error = err.str();
    return code;
  }
};

TEST_F(TestDerivedRefs, WritesARefMarkedDerivedAsADerivedRelationKind) {
  std::string out;
  std::string err;
  ASSERT_EQ(facts("domain d {\n  entity s : dynamic {\n    ref owns -> s [0..*] : depends derived inverse owned-by\n"
                  "    ref via -> s [0..*] derived\n    ref next -> s [0..1] : about\n  }\n}\n", out, err), 0) << err;
  std::map<std::string, bool> derived;
  const Json written = Json::parse(out);
  for (const Json& k : written["relation_kinds"]) derived[k["name"].get<std::string>()] = k["derived"].get<bool>();
  EXPECT_EQ(derived, (std::map<std::string, bool>{{"next", false}, {"owns", true}, {"via", true}}));
}

TEST_F(TestDerivedRefs, RefusesADomainThatNamesARefOrABaseDerived) {
  std::string out;
  std::string err;
  EXPECT_EQ(facts("domain d {\n  entity s : dynamic {\n    ref derived -> s [0..1]\n  }\n}\n", out, err), 2);
  EXPECT_EQ(err, "dd: entity d:s: a ref is named derived, which is a ref's mark\n");
  EXPECT_EQ(facts("domain d {\n  entity s : dynamic {\n    ref next -> s [0..1] : derived\n  }\n}\n", out, err), 2);
  EXPECT_EQ(err, "dd: entity d:s: ref next has the base derived, which is a ref's mark\n");
}
