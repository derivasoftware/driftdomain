#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Binder.hpp"
#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Finding.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Naming.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/Validator.hpp"
#include "drift/dd/store/rules/Vacuity.hpp"

namespace drift::dd::store::rules {

/// The rules and definitions a document writes, read and held to the language and the model as ds's Evaluator does
/// before it evaluates any (DS-960): each bound (E-SYNTAX when a clause does not parse), its one-word names made the
/// entities they name, validated, and checked for vacuity. What is not valid is not evaluated.
class Rules {
 public:
  /// One rule or definition as the document writes it: its clauses by keyword, a definition's parameters.
  struct Written {
    std::string id;
    bool rule = true;
    std::map<std::string, std::string> clauses;
    std::vector<std::string> parameters;
  };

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
  }

  const std::vector<Finding>& findings() const { return found_; }
  const std::map<std::string, Formula>& formulas() const { return formulas_; }
  bool valid(const std::string& id) const { return formulas_.count(id) && !invalid_.count(id); }

 private:
  Resolver resolver_;
  std::map<std::string, Formula> formulas_;
  std::set<std::string> invalid_;
  std::vector<Finding> found_;
};

}  // namespace drift::dd::store::rules
