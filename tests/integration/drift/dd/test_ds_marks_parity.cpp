// The driftspec domain marks what ds's metamodel marks (DS-1093, the Owner's decision 3 of 2026-12-11): the relations
// ds makes from what is written are the ones the domain marks derived, and the kinds whose children ds knows by their
// place are the ones the domain's ordered contains refs hold. ds's side is tests/fixtures/engine/driftspec/ds/
// metamodel.json, the marks of ds's export (README); the domain's is what dd facts gives over domains/driftspec.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestDsMarksParity : public ::testing::Test {
 public:
  static fs::path domain() { return fs::path(DD_ENGINE_FIXTURES).parent_path().parent_path().parent_path() / "domains" / "driftspec"; }

  /// What ds's export marks: the relations it makes, the kinds that keep their children's order.
  static void dsMarks(std::set<std::string>& out_derived, std::set<std::string>& out_ordered) {
    std::ifstream in(fs::path(DD_ENGINE_FIXTURES) / "driftspec" / "ds" / "metamodel.json");
    const Json metamodel = Json::parse(in);
    for (const Json& r : metamodel["relations"])
      if (r["derived"].get<bool>()) out_derived.insert(r["kind"].get<std::string>());
    for (const Json& k : metamodel["kinds"])
      if (k["ordered"].get<bool>()) out_ordered.insert(k["kind"].get<std::string>());
  }

  /// What the domain marks, as dd facts gives it: derived relation kinds, and the kinds with ordered children by the
  /// last part of their name (ds's kind names).
  static void domainMarks(std::set<std::string>& out_derived, std::set<std::string>& out_ordered) {
    std::istringstream none;
    std::ostringstream out;
    std::ostringstream err;
    ASSERT_EQ(Commands::run({"facts", domain().string()}, none, out, err), 0) << err.str();
    const Json facts = Json::parse(out.str());
    for (const Json& r : facts["relation_kinds"])
      if (r["derived"].get<bool>()) out_derived.insert(r["name"].get<std::string>());
    for (const Json& k : facts["kinds"]) {
      if (k["children"] != "ordered") continue;
      const std::string name = k["name"].get<std::string>();
      out_ordered.insert(name.substr(name.find_last_of(".:") + 1));
    }
  }
};

TEST_F(TestDsMarksParity, MarksTheRelationsDsMakesDerivedAndTheKindsThatKeepOrderOrdered) {
  std::set<std::string> dsDerived, dsOrdered, domainDerived, domainOrdered;
  dsMarks(dsDerived, dsOrdered);
  domainMarks(domainDerived, domainOrdered);
  ASSERT_FALSE(dsDerived.empty());
  EXPECT_EQ(domainDerived, dsDerived);
  EXPECT_EQ(domainOrdered, dsOrdered);
}
