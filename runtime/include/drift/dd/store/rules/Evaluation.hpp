#ifndef DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/Extension.hpp"
#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/FreshRows.hpp"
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
/// first answer binds beyond the subject and the case of each definition it went through. It costs what ds's does
/// (DS-1015): a stratum with no recursion in one pass, a recursive one by passes that each read what the pass before
/// found, and a never whose claim has fewer facts than its ranges' product found from the claim's side.
class Evaluation {
 public:
  using Bindings = Variables::Bindings;

  Evaluation(const Facts& facts, const Resolver& resolver, const std::map<std::string, Formula>& formulas)
      : facts_(facts), resolver_(resolver), formulas_(formulas), strata_(formulas, resolver), solver_(facts, resolver, texts_, derived_) {}

  /// E-RULE-UNSTRATIFIED for each definition with no stratum, then E-RULE-BROKEN for each subject that breaks a valid
  /// rule, into `out`; `invalid` gains what rests on an invalid definition.
  /// How many steps the solver has taken (DS-1015): what the cost tests count, as ds's Solver::steps.
  std::size_t steps() const { return solver_.steps(); }

  void run(std::set<std::string>& invalid, std::vector<RuleFinding>& out) {
    for (const std::string& d : strata_.stratify(invalid))
      out.push_back({"E-RULE-UNSTRATIFIED", d, d + " negates itself through recursion: no order of evaluation decides it"});
    for (const auto& level : strata_.levels(invalid)) fixpoint(level.second);
    for (const auto& [id, f] : formulas_)
      if (f.rule && !invalid.count(id)) evaluate(f, out);
  }

 private:
  static constexpr std::size_t kReportsPerRule = 10;

  // the definitions of a stratum: where none reaches itself through the others, one pass, each after those of the
  // stratum it applies; with recursion, a first pass and then passes until one finds nothing
  void fixpoint(const std::vector<std::string>& definitions) {
    for (const std::string& d : definitions) derived_[d];
    const std::vector<std::string> order = strata_.dependencyOrder(definitions);
    const bool recursive = order.empty() && !definitions.empty();
    for (const std::string& d : recursive ? definitions : order)
      for (const auto& c : formulas_.at(d).cases) derive(formulas_.at(d), c, nullptr);
    if (recursive) passes(definitions);
  }

  // each pass solves a case once for each of its calls to a definition of the stratum, that call reading what the pass
  // before found and no more (ds's REQ-00755-1)
  void passes(const std::vector<std::string>& definitions) {
    std::map<std::string, std::size_t> from;  // where what the pass before found begins; at first, all there is
    for (const std::string& d : definitions) from[d] = 0;
    for (bool found = true; found;) {
      std::map<std::string, std::size_t> to;
      for (const std::string& d : definitions) to[d] = derived_[d].size();
      for (const std::string& d : definitions) pass(formulas_.at(d), from, to);
      found = false;
      for (const std::string& d : definitions) found = found || derived_[d].size() > to[d];
      from = to;
    }
  }

  void pass(const Formula& definition, const std::map<std::string, std::size_t>& from, const std::map<std::string, std::size_t>& to) {
    for (const auto& c : definition.cases)
      for (std::size_t i = 0; i < c.size(); ++i) {
        if (c[i].negated || c[i].form != Literal::Form::Call) continue;
        const auto end = to.find(strata_.definitionOf(definition.id, c[i].word));
        if (end == to.end() || from.at(end->first) == end->second) continue;
        const FreshRows fresh{i, from.at(end->first), end->second};
        derive(definition, c, &fresh);
      }
  }

  // a case's answers, one for each tuple of the parameters, kept as what the definition holds for
  void derive(const Formula& definition, const std::vector<Literal>& body, const FreshRows* fresh) {
    const Variables variables(definition);
    std::vector<int> parameters;
    for (const std::string& p : definition.parameters) parameters.push_back(variables.slotOf(p));
    if (std::find(parameters.begin(), parameters.end(), -1) != parameters.end()) return;  // the validator says so
    for (const Bindings& b : solver_.solveDistinct(definition.id, body, variables, parameters, fresh)) {
      Extension::Tuple tuple;
      for (const int p : parameters) {
        if (!b[static_cast<std::size_t>(p)]) break;
        tuple.push_back(*b[static_cast<std::size_t>(p)]);
      }
      if (tuple.size() == parameters.size()) derived_[definition.id].insert(std::move(tuple));
    }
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
    // a never is broken only where its claim has an answer: those bindings, found from the claim's side when it has
    // fewer facts than the ranges bind (ds's DS-707); anything else, every binding of the ranges, then of where
    if (rule.never && claimDrives(rule)) {
      for (Bindings& b : breakers(rule, variables)) tryClaim(std::move(b));
    } else {
      walk(rule, variables, 0, Bindings(variables.size(), nullptr), tryClaim);
    }
    tell(rule, variables, breaking, out);
  }

  // whether a literal of the where or the claim has fewer facts than the product of what the ranges walk
  bool claimDrives(const Formula& rule) const {
    double walked = 1;
    for (const Range& r : rule.ranges) walked *= static_cast<double>(this->walked(rule, r).size());
    double fewest = -1;
    for (const std::vector<Literal>* body : {&rule.where, &rule.claims.front()})
      for (const Literal& l : *body) {
        const double n = counted(rule.id, l);
        if (n >= 0 && (fewest < 0 || n < fewest)) fewest = n;
      }
    return fewest >= 0 && fewest < walked;
  }

  // how many facts a relation or a call has; -1 for any other literal, or a negated one
  double counted(const std::string& owner, const Literal& l) const {
    if (l.negated) return -1;
    if (l.form == Literal::Form::Relation) return static_cast<double>(facts_.pairs(l.word));
    if (l.form != Literal::Form::Call) return -1;
    const auto found = derived_.find(resolver_.resolve(l.word, Names::outer(owner)));
    return found == derived_.end() ? 0 : static_cast<double>(found->second.size());
  }

  // the subjects the claim's answers give: the ranges as the kinds they range over, the where and the claim solved as
  // one body in whatever order is cheapest; a scoped range's answer kept when its scope holds it; each subject once,
  // bound as walking the ranges and solving the where would bind it
  std::vector<Bindings> breakers(const Formula& rule, const Variables& variables) {
    const std::vector<Literal>& body = driven(rule);
    std::vector<bool> subject(variables.size(), false);
    for (const Range& r : rule.ranges) subject[static_cast<std::size_t>(variables.slotOf(r.variable))] = true;
    for (const Literal& l : rule.where)
      for (const Term& t : l.terms)
        if (t.variable && variables.slotOf(t.name()) >= 0) subject[static_cast<std::size_t>(variables.slotOf(t.name()))] = true;
    std::vector<std::pair<int, std::set<const std::string*>>> scoped;  // a scoped range: the slot, and what its scope holds
    for (const Range& r : rule.ranges)
      if (r.scoped) scoped.push_back({variables.slotOf(r.variable), inside(rule, r)});
    std::vector<Bindings> out;
    std::set<Bindings> seen;
    for (Bindings& answer : solver_.solve(rule.id, body, variables, Bindings(variables.size(), nullptr), false, true)) {
      if (!fits(scoped, answer)) continue;
      for (std::size_t s = 0; s < answer.size(); ++s)
        if (!subject[s]) answer[s] = nullptr;
      if (seen.insert(answer).second) out.push_back(std::move(answer));
    }
    return out;
  }

  // the body a never is driven by, made once: the solver keeps what it compiles by the body's place
  const std::vector<Literal>& driven(const Formula& rule) {
    const auto made = drives_.find(rule.id);
    if (made != drives_.end()) return made->second;
    std::vector<Literal> body;
    for (const Range& r : rule.ranges) {
      Literal kind;
      kind.form = Literal::Form::Kind;
      kind.word = r.kind;
      Term term;
      term.text = r.variable;
      term.parts = {r.variable};
      term.variable = true;
      kind.terms.push_back(term);
      body.push_back(kind);
    }
    body.insert(body.end(), rule.where.begin(), rule.where.end());
    body.insert(body.end(), rule.claims.front().begin(), rule.claims.front().end());
    return drives_.emplace(rule.id, std::move(body)).first->second;
  }

  std::set<const std::string*> inside(const Formula& rule, const Range& r) {
    std::set<const std::string*> out;
    for (const std::string& e : walked(rule, r)) out.insert(texts_.text(e));
    return out;
  }

  static bool fits(const std::vector<std::pair<int, std::set<const std::string*>>>& scoped, const Bindings& answer) {
    for (const auto& s : scoped) {
      const std::string* at = answer[static_cast<std::size_t>(s.first)];
      if (!at || !s.second.count(at)) return false;
    }
    return true;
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

  // whether a box holds an entity: what contains it, outward; an entity nothing contains is in the box it is declared
  // in, and in what holds that box, as ds's Facts::eachBoxAround reads it (DS-1017)
  bool holds(const std::string& box, const std::string& inner) const {
    std::string up = facts_.parentOf(inner);
    if (up.empty()) up = facts_.declaredIn(inner);
    for (; !up.empty(); up = facts_.parentOf(up))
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
      // the finding sits on what breaks the rule, the first thing it ranges over, as ds places it (DS-1016)
      const std::string* first = rule.ranges.empty() ? nullptr : subject[static_cast<std::size_t>(variables.slotOf(rule.ranges.front().variable))];
      out.push_back({"E-RULE-BROKEN", rule.id, rule.id + " " + message, first ? *first : std::string()});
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
  std::map<std::string, std::vector<Literal>> drives_;  ///< by rule: the body a never is driven by from its claim
  Solver solver_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_EVALUATION_HPP
