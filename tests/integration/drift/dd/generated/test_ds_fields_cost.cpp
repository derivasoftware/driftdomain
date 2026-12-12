// A binding over the fields an entity writes and its kind does not declare, as the ds generator writes it (DS-1031),
// costs in proportion to the model, as DS-953's rule asks of every generated check: W-FIELD-UNKNOWN's checks over a kind
// of ds, and over a base under each kind descending from it (DS-1032), walk each entity's fields once, asking the
// metamodel of each. Generated from domains/driftspec and compiled
// against the double of ds's model, run on N and 2N rules, steps, messages and classes writing declared and undeclared fields,
// their instructions grow less than 2^1.5 times, by prueba's counter (DDEV-1655), never timed. Where nothing counts the
// test skips naming why; the hang guard is ctest's TIMEOUT (CMakeLists.txt).
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/check/BehaviourChecks.hpp"
#include "drift/ds/check/LogicChecks.hpp"
#include "drift/ds/check/StructureChecks.hpp"
#include "drift/ds/check/ViewChecks.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DS_FIELDS_COST_COUNTER 1
#endif

using drift::ds::check::Context;
namespace model = drift::ds::model;

class TestDsFieldsCost : public ::testing::Test {
 public:
  static constexpr double kHangSeconds = 10;

  /// n/4 rules, steps, messages and classes (a class checked through common.structure), each writing two declared
  /// fields; one in four also writes colour and size, which no kind declares.
  static model::Model sized(int n) {
    model::Model m;
    for (int i = 0; i < n / 4; ++i) {
      const std::string at = std::to_string(i);
      model::Entity r{model::Kind::Rule, "RULE-" + at, {{"for", "class c"}, {"holds", "c is class"}}, {}, false, "RULE-" + at};
      model::Entity s{model::Kind::Step, "diagram:W::" + at, {{"show", "d"}, {"text", "t"}}, {}, false, at};
      model::Entity g{model::Kind::Message, "S::m" + at, {{"from", "a"}, {"to", "b"}}, {}, false, "m" + at};
      model::Entity c{model::Kind::Class, "shop@C" + at, {{"visibility", "+"}, {"note", "n"}}, {}, false, "C" + at};
      if (i % 4 == 0)
        for (model::Entity* e : {&r, &s, &g, &c}) e->fields.insert({{"colour", "red"}, {"size", "2"}});
      for (const model::Entity& e : {r, s, g, c}) m.declare(e);
    }
    return m;
  }

  static std::vector<drift::core::finding::Finding> run(const model::Model& m) {
    std::vector<drift::core::finding::Finding> out;
    drift::ds::check::BehaviourChecks::run(Context(m), out);
    drift::ds::check::LogicChecks::run(Context(m), out);
    drift::ds::check::ViewChecks::run(Context(m), out);
    drift::ds::check::StructureChecks::run(Context(m), out);
    return out;
  }

  /// The checks' instructions on `m`, or 0 with `why` set where nothing counts.
  static std::uint64_t counted(const model::Model& m, std::string& why) {
#ifdef DS_FIELDS_COST_COUNTER
    std::vector<drift::core::finding::Finding> out;
    const Context context(m);
    const prueba::Count c = prueba::Instructions::count([&] {
      drift::ds::check::BehaviourChecks::run(context, out);
      drift::ds::check::LogicChecks::run(context, out);
      drift::ds::check::ViewChecks::run(context, out);
      drift::ds::check::StructureChecks::run(context, out);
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

TEST_F(TestDsFieldsCost, FindsWhatTheSizedModelBreaks) {
  std::size_t unknown = 0;
  for (const auto& f : run(sized(96)))
    if (f.code == "W-FIELD-UNKNOWN") ++unknown;
  EXPECT_EQ(unknown, 6u * 4u * 2u);  // of 24 of each kind, 6 write colour and size
}

TEST_F(TestDsFieldsCost, GrowsLinearlyWithTheModel) {
  const model::Model small = sized(6000), large = sized(12000);
  run(small);  // the keys are made at their first call, not counted
  std::string why;
  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t a = counted(small, why), b = counted(large, why);
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  ASSERT_LT(seconds, kHangSeconds) << "the run ended too slow: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(why);
  const double growth = static_cast<double>(b) / static_cast<double>(a);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, 2.83) << a << " instructions at 6000 entities, " << b << " at 12000";
}
