#ifndef DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Solver.hpp"
#include "drift/dd/store/rules/Texts.hpp"
#include "drift/dd/store/rules/Variables.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A rule evaluated over the facts as ds's check::Evaluator evaluates it (DS-960, phase 2): every binding of its ranges
/// in their order and of its where, each kept when its holds has no answer or its never has one; the subjects told in
/// the order of their (variable, text) pairs, ten findings and then how many more, each naming what the never's first
/// answer binds beyond the subject.
class Evaluation {
 public:
  using Bindings = Variables::Bindings;

  Evaluation(const Facts& facts, const Resolver& resolver) : facts_(facts), resolver_(resolver), solver_(facts, resolver, texts_) {}

  /// E-RULE-BROKEN for each subject that breaks the rule, into `out`.
  void evaluate(const Formula& rule, std::vector<RuleFinding>& out) {
    if (rule.claims.size() != 1) return;  // W-RULE-NO-CLAIM says so
    if (unanswered(rule.where) || unanswered(rule.claims.front())) return;  // definitions in phase 3, arg() later
    const Variables variables(rule);
    const auto order = [&variables](const Bindings& a, const Bindings& b) { return variables.before(a, b); };
    std::map<Bindings, Bindings, decltype(order)> breaking(order);
    const auto& claim = rule.claims.front();
    const auto tryClaim = [&](Bindings subject) {
      const auto found = solver_.solve(rule.id, claim, variables, subject, true);
      if (found.empty() == rule.never) return;
      Bindings answer = rule.never ? found.front() : Bindings();
      breaking.emplace(std::move(subject), std::move(answer));
    };
    walk(rule, variables, 0, Bindings(variables.size(), nullptr), tryClaim);
    tell(rule, variables, breaking, out);
  }

 private:
  static constexpr std::size_t kReportsPerRule = 10;

  // every binding of the ranges from the i-th, then of the where, each tried
  void walk(const Formula& rule, const Variables& variables, std::size_t i, const Bindings& b, const std::function<void(Bindings)>& tryClaim) {
    if (i == rule.ranges.size()) {
      for (auto& w : solver_.solve(rule.id, rule.where, variables, b, false)) tryClaim(std::move(w));
      return;
    }
    const Range& r = rule.ranges[i];
    const int slot = variables.slotOf(r.variable);
    for (const std::string& entity : walked(rule, r)) {
      const std::string* at = texts_.text(entity);
      if (b[slot] && b[slot] != at) continue;
      Bindings next = b;
      next[slot] = at;
      walk(rule, variables, i + 1, next, tryClaim);
    }
  }

  // what a range binds: the entities of its kind, inside its box when it names one that resolves
  std::vector<std::string> walked(const Formula& rule, const Range& r) const {
    std::vector<std::string> all = facts_.members(r.kind);
    const std::string box = r.scoped ? resolver_.resolve(r.scope.text, Names::outer(rule.id)) : std::string();
    if (box.empty()) return all;
    std::vector<std::string> inside;
    for (const std::string& e : all)
      if (holds(box, e)) inside.push_back(e);
    return inside;
  }

  bool holds(const std::string& box, const std::string& inner) const {
    for (std::string up = facts_.parentOf(inner); !up.empty(); up = facts_.parentOf(up))
      if (up == box) return true;
    return false;
  }

  template <class Breaking>
  void tell(const Formula& rule, const Variables& variables, const Breaking& breaking, std::vector<RuleFinding>& out) const {
    std::size_t broken = 0;
    for (const auto& broke : breaking) {
      if (++broken > kReportsPerRule) continue;
      const Bindings& subject = broke.first;
      Bindings witness(variables.size(), nullptr);  // what the never's answer binds beyond the subject
      if (rule.never)
        for (std::size_t s = 0; s < variables.size(); ++s)
          if (!subject[s]) witness[s] = broke.second[s];
      const auto named = variables.pairs(subject);
      const auto beyond = variables.pairs(witness);
      std::string message = "is broken";
      if (!named.empty()) message += " for " + describe(named);
      if (rule.never && !beyond.empty()) message += ": " + describe(beyond);
      out.push_back({"E-RULE-BROKEN", rule.id, rule.id + " " + message});
    }
    if (broken > kReportsPerRule)
      out.push_back({"E-RULE-BROKEN", rule.id, rule.id + " is broken " + std::to_string(broken - kReportsPerRule) + " more times"});
  }

  /// Whether a body has a literal the solver does not answer yet, negated or not: a definition applied (until phase 3
  /// evaluates definitions) or arg() (a sequence's calls are no facts of an instance document yet). Such a rule is not
  /// evaluated rather than told broken, or kept, on every binding.
  static bool unanswered(const std::vector<Literal>& body) {
    for (const Literal& l : body)
      if (l.form == Literal::Form::Call || l.form == Literal::Form::Arg) return true;
    return false;
  }

  static std::string describe(const std::vector<std::pair<std::string, std::string>>& bindings) {
    std::string out;
    for (const auto& b : bindings) out += (out.empty() ? "" : ", ") + b.first + " = " + b.second;
    return out;
  }

  const Facts& facts_;
  const Resolver& resolver_;
  Texts texts_;
  Solver solver_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP
