// What the rules a document writes cost, counted (DS-1015): the solver's steps over a document grown from n chains of
// four classes to 2n, for a recursive definition, a never that applies it with its first argument bound, and a never
// over two ranges whose claim has fewer facts than the ranges' product. Steps, not time: the count is the same on
// every machine, so CI runs it.
#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Binder.hpp"
#include "drift/dd/store/rules/Evaluation.hpp"
#include "drift/dd/store/rules/Naming.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/TableFacts.hpp"
#include "drift/dd/store/rules/Tables.hpp"

using namespace drift::dd::store::rules;

namespace {
constexpr double kLinear = 2.2;  // twice the facts, at most this many times the steps

// module p@m holds n chains of four classes, each inheriting the next, and the rules and the definition
Tables chains(int n) {
  Tables t;
  t.kinds = {{"module", -1, {}, {{"holds", 0}}}, {"class", -1, {}, {{"inherits", 1}}}, {"rule", -1, {}, {}}, {"definition", -1, {}, {}}};
  t.refs = {{"holds", "", true, false, {1, 2, 3}}, {"inherits", "inherited-by", false, false, {1}}};
  TableInstance module{"p@m", 0, {}, {{"holds", {}}}};
  t.instances.push_back(module);
  for (const std::string formula : {"derives", "no-deep-chains", "no-mutual-bases"}) {
    t.instances[0].refs[0].second.push_back(static_cast<int>(t.instances.size()));
    t.instances.push_back({"p@m::" + formula, formula == "derives" ? 3 : 2, {}, {}});
  }
  for (int c = 0; c < n; ++c)
    for (int k = 0; k < 4; ++k) {
      const int at = static_cast<int>(t.instances.size());
      t.instances[0].refs[0].second.push_back(at);
      TableInstance cls{"p@m::C" + std::to_string(c) + "_" + std::to_string(k), 1, {}, {}};
      if (k < 3) cls.refs.push_back({"inherits", {at + 1}});
      t.instances.push_back(cls);
    }
  return t;
}

struct Counted {
  std::size_t steps = 0;
  std::vector<std::string> said;
};

Counted evaluated(int n) {
  const Tables t = chains(n);
  const TableFacts facts(t);
  std::vector<RuleFinding> found;
  const auto bound = [&](const std::string& id, bool rule, const std::map<std::string, std::string>& clauses,
                         const std::vector<std::string>& parameters) {
    Formula f = *Binder(facts).bind(id, rule, clauses, parameters, found);
    Naming(facts).name(f);
    return f;
  };
  std::map<std::string, Formula> formulas;
  formulas.emplace("p@m::derives", bound("p@m::derives", false, {{"if", "a inherits b; a inherits m, derives(m, b)"}}, {"a", "b"}));
  formulas.emplace("p@m::no-deep-chains", bound("p@m::no-deep-chains", true, {{"for", "class c"}, {"never", "derives(c, d), not c inherits d"}}, {}));
  formulas.emplace("p@m::no-mutual-bases", bound("p@m::no-mutual-bases", true, {{"for", "class c, class d"}, {"never", "c inherits d, d inherits c"}}, {}));
  EXPECT_TRUE(found.empty());
  const Resolver resolver(facts);
  std::set<std::string> invalid;
  std::vector<RuleFinding> out;
  Evaluation evaluation(facts, resolver, formulas);
  evaluation.run(invalid, out);
  Counted counted{evaluation.steps(), {}};
  for (const RuleFinding& f : out) counted.said.push_back(f.message);
  return counted;
}
}  // namespace

TEST(TestRulesCost, RecursionAndNeversCostStepsThatGrowLinearlyWithTheFacts) {
  const Counted small = evaluated(200);
  const Counted large = evaluated(400);
  ASSERT_EQ(small.said.size(), 11u);  // ten findings of no-deep-chains, then how many more
  EXPECT_EQ(small.said.front(), "p@m::no-deep-chains is broken for c = p@m::C0_0: d = p@m::C0_2 (derives: m = p@m::C0_1)");
  EXPECT_EQ(small.said.back(), "p@m::no-deep-chains is broken 390 more times");  // two of four classes in each chain
  EXPECT_EQ(large.said.back(), "p@m::no-deep-chains is broken 790 more times");
  EXPECT_LT(static_cast<double>(large.steps), kLinear * static_cast<double>(small.steps))
      << small.steps << " steps for 200 chains, " << large.steps << " for 400";
}
