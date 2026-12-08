#ifndef DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP

#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/Extension.hpp"
#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Solver.hpp"
#include "drift/dd/store/rules/Strata.hpp"
#include "drift/dd/store/rules/Texts.hpp"
#include "drift/dd/store/rules/Variables.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// The rules and definitions evaluated over the facts as ds's check::Evaluator evaluates them (DS-960, phases 2 and 3):
/// the definitions placed in strata and computed, stratum by stratum, to their fixpoint; then each rule, every binding
/// of its ranges in their order and of its where, kept when its holds has no answer or its never has one; the subjects
/// told in the order of their (variable, text) pairs, ten findings and then how many more, each naming what the never's
/// first answer binds beyond the subject and the case of each definition it went through.
class Evaluation {
 public:
  using Bindings = Variables::Bindings;

  Evaluation(const Facts& facts, const Resolver& resolver, const std::map<std::string, Formula>& formulas)
      : facts_(facts), resolver_(resolver), formulas_(formulas), strata_(formulas, resolver), solver_(facts, resolver, texts_, derived_) {}

  /// E-RULE-UNSTRATIFIED for each definition with no stratum, then E-RULE-BROKEN for each subject that breaks a valid
  /// rule, into `out`; `invalid` gains what rests on an invalid definition.
  void run(std::set<std::string>& invalid, std::vector<RuleFinding>& out) {
    for (const std::string& d : strata_.stratify(invalid))
      out.push_back({"E-RULE-UNSTRATIFIED", d, d + " negates itself through recursion: no order of evaluation decides it"});
    for (const auto& level : strata_.levels(invalid)) fixpoint(level.second);
    for (const auto& [id, f] : formulas_)
      if (f.rule && !invalid.count(id)) evaluate(f, out);
  }

 private:
  static constexpr std::size_t kReportsPerRule = 10;

  // the definitions of a stratum, every case solved again until none holds for a tuple more
  void fixpoint(const std::vector<std::string>& definitions) {
    for (const std::string& d : definitions) derived_[d];
    for (bool grew = true; grew;) {
      grew = false;
      for (const std::string& d : definitions) grew = derive(formulas_.at(d)) || grew;
    }
  }

  bool derive(const Formula& definition) {
    const Variables variables(definition);
    bool grew = false;
    for (const auto& c : definition.cases)
      for (const Bindings& b : solver_.solve(definition.id, c, variables, Bindings(variables.size(), nullptr), false)) {
        Extension::Tuple tuple;
        for (const std::string& p : definition.parameters) {
          const int slot = variables.slotOf(p);
          if (slot < 0 || !b[static_cast<std::size_t>(slot)]) break;
          tuple.push_back(*b[static_cast<std::size_t>(slot)]);
        }
        if (tuple.size() == definition.parameters.size()) grew = derived_[definition.id].insert(std::move(tuple)) || grew;
      }
    return grew;
  }

  /// E-RULE-BROKEN for each subject that breaks the rule, into `out`.
  void evaluate(const Formula& rule, std::vector<RuleFinding>& out) {
    if (rule.claims.size() != 1) return;  // W-RULE-NO-CLAIM says so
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
  void tell(const Formula& rule, const Variables& variables, const Breaking& breaking, std::vector<RuleFinding>& out) {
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
      if (rule.never) message += through(rule.id, rule.claims.front(), variables, broke.second);
      out.push_back({"E-RULE-BROKEN", rule.id, rule.id + " " + message});
    }
    if (broken > kReportsPerRule)
      out.push_back({"E-RULE-BROKEN", rule.id, rule.id + " is broken " + std::to_string(broken - kReportsPerRule) + " more times"});
  }

  /// What a never's answer went through in each definition its claim applies: the first case that holds for the
  /// arguments the answer gives, as the bindings it adds, " (d: m = a::k)"; nothing for a definition whose arguments
  /// are read from a field or are values, or whose case binds nothing beyond its parameters.
  std::string through(const std::string& owner, const std::vector<Literal>& claim, const Variables& variables, const Bindings& answer) {
    std::string out;
    for (const Literal& l : claim) {
      if (l.form != Literal::Form::Call || l.negated) continue;
      const auto f = formulas_.find(strata_.definitionOf(owner, l.word));
      if (f == formulas_.end() || f->second.parameters.size() != l.terms.size()) continue;
      const Variables inner(f->second);
      Bindings seed(inner.size(), nullptr);
      if (!seeded(owner, l, variables, answer, f->second, inner, seed)) continue;
      out += wentThrough(l.word, f->second, inner, seed);
    }
    return out;
  }

  // the definition's parameters, as the answer gives its arguments; false when one is not known that way
  bool seeded(const std::string& owner, const Literal& l, const Variables& variables, const Bindings& answer, const Formula& definition,
              const Variables& inner, Bindings& seed) {
    for (std::size_t i = 0; i < l.terms.size(); ++i) {
      const Term& t = l.terms[i];
      const std::string* given = nullptr;
      if (t.variable && t.form == Term::Form::Name) {
        const int slot = variables.slotOf(t.text);
        given = slot < 0 ? nullptr : answer[static_cast<std::size_t>(slot)];
      } else if (!t.variable && !t.value()) {
        const std::string constant = resolver_.resolve(t.text, Names::outer(owner));
        given = constant.empty() ? nullptr : texts_.text(constant);
      }
      const int at = inner.slotOf(definition.parameters[i]);
      if (!given || at < 0) return false;
      seed[static_cast<std::size_t>(at)] = given;
    }
    return true;
  }

  std::string wentThrough(const std::string& name, const Formula& definition, const Variables& inner, const Bindings& seed) {
    for (const auto& c : definition.cases) {
      const auto found = solver_.solve(definition.id, c, inner, seed, true);
      if (found.empty()) continue;
      Bindings extra(inner.size(), nullptr);  // what the case binds beyond the parameters
      for (std::size_t s = 0; s < inner.size(); ++s)
        if (!seed[s]) extra[s] = found.front()[s];
      const auto named = inner.pairs(extra);
      return named.empty() ? std::string() : " (" + name + ": " + describe(named) + ")";
    }
    return "";
  }

  static std::string describe(const std::vector<std::pair<std::string, std::string>>& bindings) {
    std::string out;
    for (const auto& b : bindings) out += (out.empty() ? "" : ", ") + b.first + " = " + b.second;
    return out;
  }

  const Facts& facts_;
  const Resolver& resolver_;
  const std::map<std::string, Formula>& formulas_;
  Strata strata_;
  Texts texts_;
  std::map<std::string, Extension> derived_;  ///< what each definition holds for, as computed
  Solver solver_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP
