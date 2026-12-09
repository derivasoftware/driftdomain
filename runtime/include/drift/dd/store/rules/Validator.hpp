#ifndef DRIFTDOMAIN_DD_STORE_RULES_VALIDATOR_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_VALIDATOR_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Reads.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/Safety.hpp"
#include "drift/dd/store/rules/Words.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A formula held to the language and the model before it is evaluated (ds's RuleValidator::validate): everything it
/// names exists, every definition it applies takes that many arguments, every variable is bound by a positive literal
/// before anything tests it, and a definition is not called name, id or kind. False when it cannot be evaluated.
class Validator {
 public:
  Validator(const Facts& facts, const Resolver& resolver, const std::map<std::string, Formula>& formulas)
      : facts_(facts), resolver_(resolver), words_(facts, resolver, formulas), reads_(facts) {}

  bool validate(const Formula& f, std::vector<RuleFinding>& out) const {
    std::set<std::string> bound;
    std::set<std::string> told;  // the variables said to be unbound: each once, not again for what follows (DS-776)
    bool ok = ranges(f, bound, out);
    return (f.rule ? rule(f, bound, told, out) : definition(f, out)) && ok;
  }

 private:
  bool ranges(const Formula& f, std::set<std::string>& bound, std::vector<RuleFinding>& out) const {
    bool ok = true;
    for (const Range& r : f.ranges) {
      if (!facts_.kind(r.kind)) {
        out.push_back({"E-RULE-UNKNOWN", f.id, f.id + " ranges over '" + r.kind + "', which is no kind of the language", "", r.part});
        ok = false;
      }
      if (r.scoped && resolver_.resolve(r.scope.text, Names::outer(f.id)).empty()) {
        out.push_back({"E-RULE-UNKNOWN", f.id, f.id + " ranges inside '" + r.scope.text + "', which nothing declares", "", r.part});
        ok = false;
      }
      bound.insert(r.variable);
    }
    return ok;
  }

  // a where is followed by every claim, so a variable it shares with one of them is used again
  bool rule(const Formula& f, std::set<std::string>& bound, std::set<std::string>& told, std::vector<RuleFinding>& out) const {
    const std::vector<std::string> ranged(bound.begin(), bound.end());
    std::vector<const std::vector<Literal>*> all;
    for (const auto& c : f.claims) all.push_back(&c);
    all.push_back(&f.where);
    bool ok = body(f.id, f.where, Safety::usedAgain(all, ranged), bound, told, out);
    for (const auto& claim : f.claims) {
      std::set<std::string> inClaim = bound;
      std::set<std::string> toldInClaim = told;
      ok = body(f.id, claim, Safety::usedAgain({&f.where, &claim}, ranged), inClaim, toldInClaim, out) && ok;
    }
    return ok;
  }

  bool definition(const Formula& f, std::vector<RuleFinding>& out) const {
    bool ok = true;
    const std::string name = last(f.id);
    if (name == "name" || name == "id" || name == "kind") {  // what a rule reads of an entity: never a definition (DS-403)
      out.push_back({"E-RULE-RESERVED", f.id, f.id + " takes the name '" + name + "', which a rule reads as " + name + "(x): name it otherwise"});
      ok = false;
    }
    for (const auto& c : f.cases) {
      std::set<std::string> inCase;
      std::set<std::string> toldInCase;
      ok = body(f.id, c, Safety::usedAgain({&c}, f.parameters), inCase, toldInCase, out) && ok;
      for (const std::string& p : f.parameters) {
        if (inCase.count(p) || toldInCase.count(p) || c.empty()) continue;
        out.push_back({"E-RULE-UNSAFE", f.id, f.id + " leaves its parameter '" + p + "' unbound in one of its cases: name it in a positive literal",
                       "", c.front().part});  // on the case's first literal, as ds places it
        ok = false;
      }
    }
    return ok;
  }

  bool body(const std::string& id, const std::vector<Literal>& literals, const std::set<std::string>& again,
            std::set<std::string>& bound, std::set<std::string>& told, std::vector<RuleFinding>& out) const {
    bool ok = true;
    for (const Literal& l : literals) {
      ok = words_.check(id, l, out) && ok;
      ok = reads_.check(id, l, out) && ok;
    }
    return Safety::check(id, literals, again, bound, told, out) && ok;
  }

  // the last name of an id: p@m::d -> d, p@d -> d
  static std::string last(const std::string& id) {
    const std::size_t colons = id.rfind("::");
    const std::size_t at = id.rfind('@');
    if (colons != std::string::npos && (at == std::string::npos || colons > at)) return id.substr(colons + 2);
    return at == std::string::npos ? id : id.substr(at + 1);
  }

  const Facts& facts_;
  const Resolver& resolver_;
  Words words_;
  Reads reads_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_VALIDATOR_HPP
