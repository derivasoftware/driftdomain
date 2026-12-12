// The cycle walk the ds generator writes (DS-1051), generated from domains/driftspec and compiled against the double of
// ds's model: one walk per cycle check, over the edges of its ref whose two ends are of its kinds. ds walks the ref whole,
// once; the two agree because ds joins refines and inherits only within one kind (Linker::kindAllowed against the
// metamodel's pairs), so a model ds can build has no edge between two kinds. Here a class's cycle and a use case's,
// both inherits, are each found by their own walk, as ds's one walk finds both; and an edge between a class and a use
// case, which ds refuses before it relates, is walked by neither. Its cost grows with the model as DS-953's rule asks,
// counted by prueba's counter (DDEV-1655), never timed; where nothing counts the test skips, naming why.
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"

#include <chrono>
#include <cstdint>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "drift/ds/check/ArtefactChecks.hpp"
#include "drift/ds/check/StructureChecks.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DS_CYCLE_COST_COUNTER 1
#endif

using drift::ds::check::Context;
namespace model = drift::ds::model;

class TestDsCycleWalk : public ::testing::Test {
 public:
  static constexpr double kHangSeconds = 10;
  using Seen = std::set<std::tuple<std::string, std::string, std::string, int>>;  // code, subject, message, line

  static void declare(model::Model& m, model::Kind kind, const std::string& id) { m.declare({kind, id, {}, {"m.ds", 1}, false, id}); }

  static void relate(model::Model& m, const std::string& kind, const std::string& from, const std::string& to, int line) {
    m.relate({kind, from, to, {"m.ds", line}});
  }

  static std::vector<drift::core::finding::Finding> run(const model::Model& m) {
    std::vector<drift::core::finding::Finding> out;
    drift::ds::check::ArtefactChecks::run(Context(m), out);
    drift::ds::check::StructureChecks::run(Context(m), out);
    return out;
  }

  static Seen cycles(const model::Model& m) {
    Seen out;
    for (const auto& f : run(m))
      if (f.code == "E-REFINES-CYCLE" || f.code == "E-INHERITANCE-CYCLE") out.insert({f.code, f.subject, f.message, f.location.line});
    return out;
  }

  /// n requirements, each three a cycle: REQ-i refines REQ-i+1 refines REQ-i+2 refines REQ-i.
  static model::Model sized(int n) {
    model::Model m;
    for (int i = 0; i < n; ++i) declare(m, model::Kind::Requirement, "REQ-" + std::to_string(i));
    for (int i = 0; i + 2 < n; i += 3) {
      relate(m, "refines", "REQ-" + std::to_string(i), "REQ-" + std::to_string(i + 1), i);
      relate(m, "refines", "REQ-" + std::to_string(i + 1), "REQ-" + std::to_string(i + 2), i + 1);
      relate(m, "refines", "REQ-" + std::to_string(i + 2), "REQ-" + std::to_string(i), i + 2);
    }
    return m;
  }

  static std::uint64_t counted(const model::Model& m, std::string& why) {
#ifdef DS_CYCLE_COST_COUNTER
    std::vector<drift::core::finding::Finding> out;
    const Context context(m);
    const prueba::Count c = prueba::Instructions::count([&] { drift::ds::check::ArtefactChecks::run(context, out); });
    if (!c.counted) why = "no instruction counter: " + c.reason;
    return c.counted ? c.instructions : 0;
#else
    run(m);
    why = "no instruction counter: prueba is not reachable from this build (configure with -DPRUEBA_INCLUDE_DIR)";
    return 0;
#endif
  }
};

TEST_F(TestDsCycleWalk, AClassCycleAndAUseCaseCycleOfOneRefAreEachFoundByTheirOwnWalk) {
  model::Model m;
  for (const char* id : {"p@m::A", "p@m::B"}) declare(m, model::Kind::Class, id);
  for (const char* id : {"UC-1", "UC-2"}) declare(m, model::Kind::UseCase, id);
  relate(m, "inherits", "p@m::A", "p@m::B", 10);
  relate(m, "inherits", "p@m::B", "p@m::A", 11);
  relate(m, "inherits", "UC-2", "UC-1", 20);
  relate(m, "inherits", "UC-1", "UC-2", 21);
  EXPECT_EQ(cycles(m), (Seen{{"E-INHERITANCE-CYCLE", "p@m::A", "a cycle: p@m::A derives from p@m::B derives from p@m::A", 11},
                             {"E-INHERITANCE-CYCLE", "UC-1", "a cycle: UC-1 derives from UC-2 derives from UC-1", 20}}));
}

TEST_F(TestDsCycleWalk, AnEdgeBetweenTwoKindsWhichDsRefusesBeforeRelatingIsWalkedByNeither) {
  model::Model m;
  declare(m, model::Kind::Class, "p@m::A");
  declare(m, model::Kind::UseCase, "UC-1");
  relate(m, "inherits", "p@m::A", "UC-1", 10);
  relate(m, "inherits", "UC-1", "p@m::A", 11);
  EXPECT_TRUE(cycles(m).empty());
}

TEST_F(TestDsCycleWalk, ACycleIsOnceFromWhereTheWalkEntersItAtTheEdgeThatClosesIt) {
  model::Model m;
  for (const char* id : {"REQ-1", "REQ-2", "REQ-3", "REQ-4"}) declare(m, model::Kind::Requirement, id);
  declare(m, model::Kind::Requirement, "REQ-5");
  m.declare({model::Kind::Requirement, "REQ-9", {}, {"m.ds", 1}, true, "REQ-9"});  // expected: no edge reaches it
  relate(m, "refines", "REQ-2", "REQ-3", 2);
  relate(m, "refines", "REQ-3", "REQ-2", 3);
  relate(m, "refines", "REQ-1", "REQ-3", 1);  // the walk enters the cycle at REQ-3 from REQ-1
  relate(m, "refines", "REQ-4", "REQ-4", 4);  // a loop to itself is no edge
  relate(m, "refines", "REQ-5", "REQ-9", 5);
  relate(m, "refines", "REQ-9", "REQ-5", 9);
  EXPECT_EQ(cycles(m), (Seen{{"E-REFINES-CYCLE", "REQ-3", "a cycle: REQ-3 refines REQ-2 refines REQ-3", 2}}));
}

TEST_F(TestDsCycleWalk, GrowsWithTheModelNoFasterThanItsSizeTimesItsLog) {
  EXPECT_EQ(run(sized(300)).size(), 100u);
  const model::Model small = sized(6000), large = sized(12000);
  std::string why;
  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t a = counted(small, why), b = counted(large, why);
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  ASSERT_LT(seconds, kHangSeconds) << "the walk hung: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(why);
  const double growth = static_cast<double>(b) / static_cast<double>(a);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, 2.83) << a << " instructions at 6000 requirements, " << b << " at 12000";
}
