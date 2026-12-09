#ifndef DRIFTDOMAIN_DD_STORE_RULES_SAFETY_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_SAFETY_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Literal.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What the positive literals of a body bind, to a fixpoint, and every variable a negation or a comparison tests that
/// none binds (E-RULE-UNSAFE), as ds's RuleValidator::validateBody decides it. Each variable is said unbound once.
class Safety {
 public:
  /// The words named more than once: by the formula itself (`named`) or in more than one literal of the bodies.
  static std::set<std::string> usedAgain(const std::vector<const std::vector<Literal>*>& bodies,
                                         const std::vector<std::string>& named) {
    std::map<std::string, int> uses;
    for (const std::string& name : named) ++uses[name];
    for (const auto* body : bodies)
      for (const Literal& l : *body) {
        std::set<std::string> here;
        for (const Term& t : l.terms)
          if (t.variable) here.insert(t.name());
        for (const std::string& name : here) ++uses[name];
      }
    std::set<std::string> out;
    for (const auto& use : uses)
      if (use.second > 1) out.insert(use.first);
    return out;
  }

  /// Binds what the body's positive literals bind into `bound`; says each variable left unbound once (`told`).
  static bool check(const std::string& id, const std::vector<Literal>& body, const std::set<std::string>& again,
                    std::set<std::string>& bound, std::set<std::string>& told, std::vector<RuleFinding>& out) {
    while (bindOnce(body, again, bound)) {
    }
    bool ok = true;
    for (const Literal& l : body)
      for (const Term& t : l.terms)
        if (!known(t, bound) && told.insert(t.name()).second) {
          out.push_back({"E-RULE-UNSAFE", id, id + " leaves the variable '" + t.name() +
                                                  "' unbound: a negation or a comparison tests only what a positive literal binds" +
                                                  (!reads(t) && readsAny(l) ? "; if it is a text, write \"" + t.name() + "\"" : ""),
                         "", l.part});
          ok = false;
        }
    return ok;
  }

  /// A comparison other than =, or a flag: it tests what is bound and binds nothing (ds's Solver::compares).
  static bool compares(const Literal& l) {
    return l.form == Literal::Form::Flag || (l.form == Literal::Form::Compare && l.word != "=");
  }

 private:
  static bool known(const Term& t, const std::set<std::string>& bound) { return !t.variable || bound.count(t.name()); }
  static bool reads(const Term& t) { return t.form == Term::Form::Field || t.form == Term::Form::Property; }
  static bool readsAny(const Literal& l) {
    for (const Term& t : l.terms)
      if (reads(t)) return true;
    return false;
  }

  // one pass: r.status and name(x) read a text, so a word an = compares with one and nothing else uses is no variable
  // but a text without its quotes (REQ-00750-1); name(x) and x.field never bind x (REQ-00349-1)
  static bool bindOnce(const std::vector<Literal>& body, const std::set<std::string>& again, std::set<std::string>& bound) {
    bool changed = false;
    for (const Literal& l : body) {
      if (l.negated || compares(l) || !binds(l, bound)) continue;
      const bool text = l.form == Literal::Form::Compare && readsAny(l);
      for (const Term& t : l.terms)
        if (t.variable && !reads(t) && (!text || again.count(t.name())) && bound.insert(t.name()).second) changed = true;
    }
    return changed;
  }

  // a relation, a kind, a call or an arg binds; an in and an = bind one side from the other
  static bool binds(const Literal& l, const std::set<std::string>& bound) {
    if (l.form == Literal::Form::Relation || l.form == Literal::Form::Kind || l.form == Literal::Form::Call ||
        l.form == Literal::Form::Arg)
      return true;
    for (const Term& t : l.terms)
      if (known(t, bound)) return true;
    return false;
  }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_SAFETY_HPP
