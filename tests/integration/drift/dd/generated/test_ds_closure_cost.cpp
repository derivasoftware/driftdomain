// any over a closure, as the ds generator writes it (DS-1030), costs in proportion to the model, as DS-953's rule asks
// of every generated check: W-USECASE-UNREALISED's closure is a set made once per walk, by one pass backwards along
// inherits from the realised use cases, each id once. Generated from domains/driftspec and compiled against the double of
// ds's model, run on N and 2N use cases in four chains as long as the model grows (where a closure made per use case
// costs the square), their instructions grow less than 2^1.5 times, by prueba's counter (DDEV-1655), never timed. Where
// nothing counts the test skips naming why; the hang guard is ctest's TIMEOUT (CMakeLists.txt).
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/check/ArtefactChecks.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DS_CLOSURE_COST_COUNTER 1
#endif

using drift::ds::check::ArtefactChecks;
using drift::ds::check::Context;
namespace model = drift::ds::model;

class TestDsClosureCost : public ::testing::Test {
 public:
  static constexpr double kHangSeconds = 10;

  /// n use cases in four chains, each inheriting the one before it; the last of chains 0 and 1 realised by an operation,
  /// so every use case of those two is realised at some depth, and none of chains 2 and 3 is.
  static model::Model sized(int n) {
    model::Model m;
    for (int c = 0; c < 4; ++c) {
      std::string before;
      for (int i = 0; i < n / 4; ++i) {
        const std::string id = "UC-" + std::to_string(c) + "-" + std::to_string(i);
        m.declare({model::Kind::UseCase, id, {}, {}, false, id});
        if (!before.empty()) m.relate({"inherits", id, before});
        before = id;
      }
      if (c < 2) m.relate({"realises", "op" + std::to_string(c), before});
    }
    return m;
  }

  static std::vector<drift::core::finding::Finding> run(const model::Model& m) {
    std::vector<drift::core::finding::Finding> out;
    ArtefactChecks::run(Context(m), out);
    return out;
  }

  /// The checks' instructions on `m`, or 0 with `why` set where nothing counts.
  static std::uint64_t counted(const model::Model& m, std::string& why) {
#ifdef DS_CLOSURE_COST_COUNTER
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

TEST_F(TestDsClosureCost, FindsWhatTheSizedModelBreaks) {
  std::size_t unrealised = 0;
  for (const auto& f : run(sized(80)))
    if (f.code == "W-USECASE-UNREALISED") ++unrealised;
  EXPECT_EQ(unrealised, 40u);  // chains 2 and 3, twenty use cases each
}

TEST_F(TestDsClosureCost, GrowsLinearlyWithTheModel) {
  const model::Model small = sized(4000), large = sized(8000);
  run(small);  // the keys are made at their first call, not counted
  std::string why;
  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t a = counted(small, why), b = counted(large, why);
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  ASSERT_LT(seconds, kHangSeconds) << "the run ended too slow: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(why);
  const double growth = static_cast<double>(b) / static_cast<double>(a);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, 2.83) << a << " instructions at 4000 use cases, " << b << " at 8000";
}
