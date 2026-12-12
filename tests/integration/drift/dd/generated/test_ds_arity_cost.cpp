// E-MSG-ARITY as the ds generator writes it (DS-1063), generated from domains/driftspec and compiled against the double
// of ds's model: a message's calls from an index made once per walk, an operation's parameters counted in one pass. Its
// cost grows with the model as DS-953's rule asks: messages and operations, N and 2N, their instructions growing less
// than 2^1.5 times, by prueba's counter (DDEV-1655), never timed; where nothing counts the test skips, naming why.
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "drift/ds/check/BehaviourChecks.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DS_ARITY_COST_COUNTER 1
#endif

using drift::ds::check::Context;
namespace model = drift::ds::model;

class TestDsArityCost : public ::testing::Test {
 public:
  static constexpr double kHangSeconds = 10;

  /// n operations, operation i taking i % 4 parameters, the last with a default when i % 3 == 0; n messages, message i
  /// calling operation i with i % 5 arguments.
  static model::Model sized(int n) {
    model::Model m;
    for (int i = 0; i < n; ++i) {
      model::Entity op{model::Kind::Operation, "p@m::I::op" + std::to_string(i), {}, {"m.ds", i}, false, "op"};
      for (int k = 0; k < i % 4; ++k) op.params.push_back({"a" + std::to_string(k), "int", ""});
      if (i % 4 && i % 3 == 0) op.params.back().defaultValue = "0";
      m.declare(op);
      const std::string id = "SEQ_s.m" + std::to_string(i);
      m.declare({model::Kind::Message, id, {{"argc", std::to_string(i % 5)}}, {"m.ds", i}, false, id});
      m.relate({"calls", id, op.id, {"m.ds", i}});
    }
    return m;
  }

  static std::size_t arity(const model::Model& m) {
    std::vector<drift::core::finding::Finding> out;
    drift::ds::check::BehaviourChecks::run(Context(m), out);
    std::size_t n = 0;
    for (const auto& f : out) n += f.code == "E-MSG-ARITY";
    return n;
  }

  static std::uint64_t counted(const model::Model& m, std::string& why) {
#ifdef DS_ARITY_COST_COUNTER
    std::vector<drift::core::finding::Finding> out;
    const Context context(m);
    const prueba::Count c = prueba::Instructions::count([&] { drift::ds::check::BehaviourChecks::run(context, out); });
    if (!c.counted) why = "no instruction counter: " + c.reason;
    return c.counted ? c.instructions : 0;
#else
    arity(m);
    why = "no instruction counter: prueba is not reachable from this build (configure with -DPRUEBA_INCLUDE_DIR)";
    return 0;
#endif
  }
};

TEST_F(TestDsArityCost, FindsEachCallThatPassesTooFewOrTooMany) {
  // a call of operation i takes i % 4, or one fewer when its last has a default; it gives i % 5
  std::size_t wrong = 0;
  for (int i = 0; i < 120; ++i) {
    const int most = i % 4, least = most - (most && i % 3 == 0 ? 1 : 0), given = i % 5;
    wrong += given < least || given > most;
  }
  EXPECT_EQ(arity(sized(120)), wrong);
}

TEST_F(TestDsArityCost, AMessageWhoseArgcIsNoWholeNumberIsSkippedAndTheRestStillChecked) {
  // std::stoi would throw and end the whole check; read as from_chars, the one message is absent, the next judged
  model::Model m;
  model::Entity op{model::Kind::Operation, "p@m::I::op", {}, {"m.ds", 1}, false, "op"};
  op.params.push_back({"a", "int", ""});
  m.declare(op);
  m.declare({model::Kind::Message, "SEQ_s.m1", {{"argc", "two"}}, {"m.ds", 2}, false, "SEQ_s.m1"});
  m.declare({model::Kind::Message, "SEQ_s.m2", {{"argc", "3"}}, {"m.ds", 3}, false, "SEQ_s.m2"});
  m.relate({"calls", "SEQ_s.m1", op.id, {"m.ds", 2}});
  m.relate({"calls", "SEQ_s.m2", op.id, {"m.ds", 3}});
  EXPECT_EQ(arity(m), 1u);
}

TEST_F(TestDsArityCost, GrowsLinearlyWithTheModel) {
  const model::Model small = sized(4000), large = sized(8000);
  arity(small);  // the keys are made at their first call, not counted
  std::string why;
  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t a = counted(small, why), b = counted(large, why);
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  ASSERT_LT(seconds, kHangSeconds) << "the check hung: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(why);
  const double growth = static_cast<double>(b) / static_cast<double>(a);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, 2.83) << a << " instructions at 4000 messages, " << b << " at 8000";
}
