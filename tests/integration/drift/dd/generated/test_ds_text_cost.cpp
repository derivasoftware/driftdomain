// The text forms the ds generator writes (DS-1029) cost in proportion to the model, as DS-953's rule asks of every
// generated check: W-RULE-NO-CLAIM (count(split(...)) in one pass, no copy) and W-DIAGRAM-DEPTH (a regex built once),
// generated from domains/driftspec and compiled against the double of ds's model, run on models of N and 2N rules and
// diagrams whose text grows with them: their instructions grow less than 2^1.5 times, by prueba's counter
// (DDEV-1655), never timed. Where nothing counts the test skips naming why. The hang guard is ctest's TIMEOUT on every
// machine (CMakeLists.txt): a runaway never reaches the bound below, which only reports a run that ended too slow.
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/check/LogicChecks.hpp"
#include "drift/ds/check/ViewChecks.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DS_TEXT_COST_COUNTER 1
#endif

using drift::ds::check::Context;
namespace model = drift::ds::model;

class TestDsTextCost : public ::testing::Test {
 public:
  static constexpr double kHangSeconds = 10;

  /// n rules, rule i saying i % 4 claims (none, one, two, three) in its holds, one in nine a never besides; n
  /// diagrams, one in three asking for a depth that is no number.
  static model::Model sized(int n) {
    model::Model m;
    for (int i = 1; i <= n; ++i) {
      model::Entity r{model::Kind::Rule, "RULE-" + std::to_string(i), {}, {}, false, "RULE-" + std::to_string(i)};
      std::string holds;
      for (int k = 0; k < i % 4; ++k) holds += (k ? "; " : "") + std::string("c") + std::to_string(i) + " is class";
      if (!holds.empty()) r.fields["holds"] = holds;
      if (i % 9 == 0) r.fields["never"] = "c is class";
      m.declare(r);
      const std::string d = "D" + std::to_string(i);
      m.declare({model::Kind::Diagram, "diagram:" + d, {{"depth", i % 3 == 0 ? "deep" : std::to_string(i % 7)}}, {}, false, d});
    }
    return m;
  }

  static std::vector<drift::core::finding::Finding> run(const model::Model& m) {
    std::vector<drift::core::finding::Finding> out;
    drift::ds::check::LogicChecks::run(Context(m), out);
    drift::ds::check::ViewChecks::run(Context(m), out);
    return out;
  }

  /// The checks' instructions on `m`, or 0 with `why` set where nothing counts.
  static std::uint64_t counted(const model::Model& m, std::string& why) {
#ifdef DS_TEXT_COST_COUNTER
    std::vector<drift::core::finding::Finding> out;
    const Context context(m);
    const prueba::Count c = prueba::Instructions::count([&] {
      drift::ds::check::LogicChecks::run(context, out);
      drift::ds::check::ViewChecks::run(context, out);
    });
    if (!c.counted) why = "no instruction counter: " + c.reason;
    return c.counted ? c.instructions : 0;
#else
    run(m);
    why = "no instruction counter: prueba is not reachable from this build (configure with -DPRUEBA_INCLUDE_DIR)";
    return 0;
#endif
  }
};

TEST_F(TestDsTextCost, FindsWhatTheSizedModelBreaks) {
  // a rule says nothing with no holds and no never; more than one claim with two or three, or one and a never; of the
  // 72 diagrams, the 24 asking 'deep'
  std::size_t none = 0, many = 0;
  for (int i = 1; i <= 72; ++i) {
    const bool never = i % 9 == 0;
    if (i % 4 == 0 && !never) ++none;
    if (i % 4 >= 2 || (i % 4 == 1 && never)) ++many;
  }
  EXPECT_EQ(run(sized(72)).size(), none + many + 24u);
}

TEST_F(TestDsTextCost, GrowsLinearlyWithTheModel) {
  const model::Model small = sized(4000), large = sized(8000);
  run(small);  // the keys and the regex are made at their first call, not counted
  std::string why;
  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t a = counted(small, why), b = counted(large, why);
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  ASSERT_LT(seconds, kHangSeconds) << "the checks hung: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(why);
  const double growth = static_cast<double>(b) / static_cast<double>(a);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, 2.83) << a << " instructions at 4000 rules and diagrams, " << b << " at 8000";
}
