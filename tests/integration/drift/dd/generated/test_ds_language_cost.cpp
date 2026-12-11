// W-LANGUAGE-UNKNOWN as the ds generator writes it (DS-1033) costs in proportion to the model, as DS-953's rule asks of
// every generated check: each box's language is cut into its parts once, and judged against the domain's languages, a
// list of a fixed length made once. Generated from domains/driftspec and compiled against the double of ds's model, run
// on N and 2N packages and modules writing a language, two, a misspelling, a version and nothing near, their
// instructions grow less than 2^1.5 times, by prueba's counter (DDEV-1655), never timed. Where nothing counts the test
// skips naming why; the hang guard is ctest's TIMEOUT (CMakeLists.txt).
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/check/StructureChecks.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DS_LANGUAGE_COST_COUNTER 1
#endif

using drift::ds::check::Context;
namespace model = drift::ds::model;

class TestDsLanguageCost : public ::testing::Test {
 public:
  static constexpr double kHangSeconds = 10;

  /// n boxes, a package and a module in turn, each writing one of five languages: a known one, two, a misspelling, a
  /// version of a known one, and one nothing is near.
  static model::Model sized(int n) {
    static const std::array<std::string, 5> kWritten = {"cpp", "cpp, go", "pythn", "python3", "zzzzz"};
    model::Model m;
    for (int i = 0; i < n; ++i) {
      const std::string at = std::to_string(i);
      m.declare({i % 2 ? model::Kind::Module : model::Kind::Package, "box" + at, {{"language", kWritten[i % 5]}}, {}, false,
                 "box" + at});
    }
    return m;
  }

  static std::vector<drift::core::finding::Finding> run(const model::Model& m) {
    std::vector<drift::core::finding::Finding> out;
    drift::ds::check::StructureChecks::run(Context(m), out);
    return out;
  }

  /// The checks' instructions on `m`, or 0 with `why` set where nothing counts.
  static std::uint64_t counted(const model::Model& m, std::string& why) {
#ifdef DS_LANGUAGE_COST_COUNTER
    std::vector<drift::core::finding::Finding> out;
    const Context context(m);
    const prueba::Count c = prueba::Instructions::count([&] { drift::ds::check::StructureChecks::run(context, out); });
    if (!c.counted) why = "no instruction counter: " + c.reason;
    return c.counted ? c.instructions : 0;
#else
    run(m);
    why = "no instruction counter: prueba is not reachable from this build (configure with -DPRUEBA_INCLUDE_DIR)";
    return 0;
#endif
  }
};

TEST_F(TestDsLanguageCost, FindsWhatTheSizedModelBreaks) {
  std::size_t unknown = 0;
  for (const auto& f : run(sized(100)))
    if (f.code == "W-LANGUAGE-UNKNOWN") ++unknown;
  EXPECT_EQ(unknown, 40u);  // of 100, 20 write two languages and 20 a misspelling
}

TEST_F(TestDsLanguageCost, GrowsLinearlyWithTheModel) {
  const model::Model small = sized(6000), large = sized(12000);
  run(small);  // the constants are made at their first call, not counted
  std::string why;
  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t a = counted(small, why), b = counted(large, why);
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  ASSERT_LT(seconds, kHangSeconds) << "the run ended too slow: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(why);
  const double growth = static_cast<double>(b) / static_cast<double>(a);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, 2.83) << a << " instructions at 6000 boxes, " << b << " at 12000";
}
