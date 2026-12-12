// The checks the ds generator writes (DS-968) cost in proportion to the model: built from the driftspec domain at
// build time, compiled against a double of ds's model (tests/support/dsdouble, ds's names and signatures), and run on
// models of N and 2N artefacts, their instructions grow less than 2^1.5 times, the generic complexity recogniser's
// bound for a superlinear site (SPIKE-complexity-2). Counted by prueba's hardware counter (DDEV-1655), never timed;
// where the machine or the build cannot count, the test skips naming why. The hang guard is ctest's TIMEOUT on every
// machine, counter or not (CMakeLists.txt): a runaway never reaches the bound below, which only reports a run that
// ended far over what the two runs take (about 0.05 s).
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/check/ArtefactChecks.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DS_ARTEFACT_COST_COUNTER 1
#endif

using drift::ds::check::ArtefactChecks;
using drift::ds::check::Context;
namespace model = drift::ds::model;

class TestDsArtefactCost : public ::testing::Test {
 public:
  /// A run that ended too slow: the two counted runs take about 0.05 s; a quadratic check at these sizes took over 1 s.
  static constexpr double kHangSeconds = 10;

  /// n requirements, one in seven a draft; a verification for four in five, by test, one in three naming no tests.
  static model::Model sized(int n) {
    model::Model m;
    for (int i = 1; i <= n; ++i) {
      const std::string req = "REQ-" + std::to_string(i) + "-1";
      m.declare({model::Kind::Requirement, req, {{"status", i % 7 == 0 ? "draft" : "approved"}}, {}, false, req});
      if (i % 5 == 0) continue;
      const std::string ver = "VER-" + std::to_string(i) + "-1";
      model::Entity v{model::Kind::Verification, ver, {{"method", "test"}}, {}, false, ver};
      if (i % 3 != 0) v.fields["tests"] = "t.cpp::T.Thing" + std::to_string(i);
      m.declare(v);
      m.relate({"verifies", ver, req});
    }
    return m;
  }

  /// The findings the checks give on `m`.
  static std::vector<drift::core::finding::Finding> run(const model::Model& m) {
    std::vector<drift::core::finding::Finding> out;
    ArtefactChecks::run(Context(m), out);
    return out;
  }

  /// The checks' instructions on `m`, or 0 with `why` set where nothing counts.
  static std::uint64_t counted(const model::Model& m, std::string& why) {
#ifdef DS_ARTEFACT_COST_COUNTER
    std::vector<drift::core::finding::Finding> out;
    const Context context(m);
    const prueba::Count c = prueba::Instructions::count([&] { ArtefactChecks::run(context, out); });
    if (!c.counted) why = "no instruction counter: " + c.reason;
    return c.counted ? c.instructions : 0;
#else
    run(m);
    why = "no instruction counter: prueba is not reachable from this build (configure with -DPRUEBA_INCLUDE_DIR)";
    return 0;
#endif
  }
};

TEST_F(TestDsArtefactCost, FindsWhatTheSizedModelBreaks) {
  // of 70: 14 unverified, 2 of them drafts; 56 verifications, 19 of them naming no tests
  EXPECT_EQ(run(sized(70)).size(), 12u + 19u);
}

TEST_F(TestDsArtefactCost, GrowsLinearlyWithTheModel) {
  const model::Model small = sized(4000), large = sized(8000);
  run(small);  // the checks' keys are made at their first call, not counted
  std::string why;
  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t a = counted(small, why), b = counted(large, why);
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  ASSERT_LT(seconds, kHangSeconds) << "the checks hung: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(why);
  const double growth = static_cast<double>(b) / static_cast<double>(a);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, 2.83) << a << " instructions at 4000 requirements, " << b << " at 8000";
}
