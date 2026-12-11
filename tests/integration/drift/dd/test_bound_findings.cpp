// A domain check's findings carry the instances it bound (DS-1083): over tests/fixtures/engine/bound, part a uses b and
// c, then b and d, and W-PART-USES says the same of a for each part it uses without naming it. dd's facts bind each
// finding to a and the part, so driftcore's delta keeps the two apart: the one bound to c is removed and the one bound
// to d added, where a subject alone saw the same two findings in both versions.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "drift/core/delta/ModelDelta.hpp"
#include "drift/core/delta/Print.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/dd/Engine.hpp"
#include "drift/dd/FactsOf.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"

namespace fs = std::filesystem;
using drift::core::delta::FindingChange;
using drift::core::delta::Print;
using drift::dd::Engine;
using drift::dd::FactsOf;
using drift::dd::Json;

class TestBoundFindings : public ::testing::Test {
 public:
  static fs::path fixture() { return fs::path(DD_ENGINE_FIXTURES) / "bound"; }

  /// The facts of a run of the parts domain over one version's instances.
  static drift::core::facts::FactBase facts(const std::string& version) {
    Engine engine;
    engine.loadIr(drift::dd::Reader::document(drift::dd::Reader::files({(fixture() / "domain").string()})));
    std::ifstream in(fixture() / (version + ".instances.json"));
    engine.loadInstances(Json::parse(in));
    return FactsOf::of(engine, engine.run(), version);
  }

  static std::vector<std::vector<std::string>> bound(const std::vector<FindingChange>& changes) {
    std::vector<std::vector<std::string>> out;
    for (const FindingChange& c : changes) out.push_back(c.bound);
    return out;
  }
};

TEST_F(TestBoundFindings, KeepsTwoFindingsOfOneCodeAndSubjectApartByWhatTheirCheckBound) {
  const auto before = facts("before");
  const auto after = facts("after");
  ASSERT_EQ(before.findings(), 2u);
  ASSERT_EQ(after.findings(), 2u);

  const auto delta = Print::diff(Print(before), Print(after));
  using Keys = std::vector<std::vector<std::string>>;
  EXPECT_EQ(bound(delta.findingsRemoved), (Keys{{"parts:a", "parts:c"}}));
  EXPECT_EQ(bound(delta.findingsAdded), (Keys{{"parts:a", "parts:d"}}));
  EXPECT_TRUE(delta.findingsChanged.empty());
}
