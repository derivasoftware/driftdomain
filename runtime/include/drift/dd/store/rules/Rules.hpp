#ifndef DRIFTDOMAIN_DD_STORE_RULES_RULES_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RULES_HPP

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Binder.hpp"
#include "drift/dd/store/rules/ClauseLines.hpp"
#include "drift/dd/store/rules/Evaluation.hpp"
#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Naming.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/Validator.hpp"
#include "drift/dd/store/rules/Vacuity.hpp"
#include "drift/dd/store/rules/Written.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// The rules and definitions a document writes, read and held to the language and the model as ds's Evaluator does
/// before it evaluates any (DS-960): each bound (E-SYNTAX when a clause does not parse), its one-word names made the
/// entities they name, validated, and checked for vacuity. What is not valid is not evaluated.
class Rules {
 public:
  Rules(const Facts& facts, const std::vector<Written>& written) : resolver_(facts) {
    const Binder binder(facts);
    const Naming naming(facts);
    for (const Written& w : written) {
      std::optional<Formula> f = binder.bind(w.id, w.rule, w.clauses, w.parameters, found_);
      if (!f) {
        invalid_.insert(w.id);
        f = Formula{w.id, w.rule, {}, {}, {}, false, {}, w.parameters};  // applied, it still takes its parameters
      } else {
        naming.name(*f);
      }
      formulas_.emplace(w.id, std::move(*f));
    }
    const Validator validator(facts, resolver_, formulas_);
    const Vacuity vacuity(facts, resolver_);
    for (const auto& [id, f] : formulas_) {
      if (invalid_.count(id)) continue;
      if (!validator.validate(f, found_)) invalid_.insert(id);
      vacuity.check(f, found_);
    }
    Evaluation(facts, resolver_, formulas_).run(invalid_, found_);  // then the definitions and every valid rule
    placed(written);
  }

  const std::vector<RuleFinding>& findings() const { return found_; }
  const std::map<std::string, Formula>& formulas() const { return formulas_; }
  bool valid(const std::string& id) const { return formulas_.count(id) && !invalid_.count(id); }

 private:
  // each finding about a part on the place its formula's clause lines write for it, when they do (DS-1019)
  void placed(const std::vector<Written>& written) {
    std::map<std::string, const Written*> by;
    for (const Written& w : written) by.emplace(w.id, &w);
    for (RuleFinding& f : found_) {
      const auto w = by.find(f.subject);
      if (w == by.end() || f.part.index < 0) continue;
      // a key whose parts dd reads other than ds wrote them is placed by none of them: no part is paired with another's
      const auto formula = formulas_.find(f.subject);
      if (formula == formulas_.end() || parts(formula->second, f.part.key) != ClauseLines::parts(w->second->lines, f.part.key))
        continue;
      if (const ClausePlace* p = ClauseLines::place(w->second->lines, f.part)) f.place = *p;
    }
  }

  // how many ranges or literals of a key the formula reads
  static std::size_t parts(const Formula& f, const std::string& key) {
    std::size_t n = 0;
    for (const Range& r : f.ranges) n += r.part.key == key;
    for (const Literal& l : f.where) n += l.part.key == key;
    for (const auto* bodies : {&f.claims, &f.cases})
      for (const auto& body : *bodies)
        for (const Literal& l : body) n += l.part.key == key;
    return n;
  }

  Resolver resolver_;
  std::map<std::string, Formula> formulas_;
  std::set<std::string> invalid_;
  std::vector<RuleFinding> found_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_RULES_HPP
