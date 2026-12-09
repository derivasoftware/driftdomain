#ifndef DRIFTDOMAIN_DD_STORE_RULES_VACUITY_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_VACUITY_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Resolver.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A relation literal whose end is bound to a kind the relation never leaves or reaches can never match: a rule that
/// rests on it is decided by vacuity (ds's RuleValidator::checkVacuity, DS-213). W-RULE-NEVER-MATCHES, reported, not
/// refused. A variable's kind is its range's, or a positive `x is k`'s; an entity's, its own.
class Vacuity {
 public:
  Vacuity(const Facts& facts, const Resolver& resolver) : facts_(facts), resolver_(resolver) {}

  void check(const Formula& f, std::vector<RuleFinding>& out) const {
    std::map<std::string, std::string> kinds;  // variable -> the kind its range or a kind literal binds it to
    for (const Range& r : f.ranges)
      if (facts_.kind(r.kind)) kinds[r.variable] = r.kind;
    learn(f.where, kinds);
    for (const auto& c : f.claims) learn(c, kinds);
    check(f, f.where, kinds, out);
    for (const auto& c : f.claims) check(f, c, kinds, out);
    for (const auto& c : f.cases) {  // each case is alone: what a variable is in one says nothing of another
      std::map<std::string, std::string> alone = kinds;
      learn(c, alone);
      check(f, c, alone, out);
    }
  }

 private:
  void learn(const std::vector<Literal>& body, std::map<std::string, std::string>& kinds) const {
    for (const Literal& l : body)
      if (l.form == Literal::Form::Kind && !l.negated && l.terms[0].variable && facts_.kind(l.word))
        kinds.emplace(l.terms[0].name(), l.word);
  }

  std::string kindOf(const Term& t, const std::map<std::string, std::string>& kinds, const std::string& scope) const {
    if (t.value()) return "";
    if (t.variable) {
      const auto it = kinds.find(t.name());
      return it == kinds.end() ? "" : it->second;
    }
    return facts_.kindOf(resolver_.resolve(t.text, scope));
  }

  void check(const Formula& f, const std::vector<Literal>& body, const std::map<std::string, std::string>& kinds,
             std::vector<RuleFinding>& out) const {
    const std::string scope = Names::outer(f.id);
    for (const Literal& l : body) {
      if (l.form != Literal::Form::Relation || !facts_.relation(l.word)) continue;
      for (int end = 0; end < 2; ++end) {
        const std::string kind = kindOf(l.terms[end], kinds, scope);
        if (kind.empty() || facts_.joins(l.word, kind, end == 0)) continue;
        out.push_back({"W-RULE-NEVER-MATCHES", f.id,
                       f.id + " writes '" + l.terms[0].text + " " + l.word + " " + l.terms[1].text + "', and " + l.word +
                           (end == 0 ? " never leaves " : " never reaches ") + kind + " (" + l.terms[end].text +
                           "): the literal matches nothing", "", l.part});
        break;
      }
    }
  }

  const Facts& facts_;
  const Resolver& resolver_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_VACUITY_HPP
