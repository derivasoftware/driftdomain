#ifndef DRIFTDOMAIN_DD_STORE_RULES_VARIABLES_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_VARIABLES_HPP

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/Formula.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// The variables of one formula, each in a fixed slot (ds's check::Variables): its ranges' variables, those its literals
/// write and its parameters, in the order of their names. A binding is a vector of one text per slot, null while
/// unbound.
class Variables {
 public:
  using Bindings = std::vector<const std::string*>;

  explicit Variables(const Formula& formula) {
    for (const Range& r : formula.ranges) names_.push_back(r.variable);
    collect(formula.where);
    for (const auto& c : formula.claims) collect(c);
    for (const auto& c : formula.cases) collect(c);
    for (const std::string& p : formula.parameters) names_.push_back(p);
    std::sort(names_.begin(), names_.end());
    names_.erase(std::unique(names_.begin(), names_.end()), names_.end());
  }

  std::size_t size() const { return names_.size(); }
  /// The slot of a variable; -1 when the formula writes none of that name.
  int slotOf(const std::string& name) const {
    const auto it = std::lower_bound(names_.begin(), names_.end(), name);
    return it == names_.end() || *it != name ? -1 : static_cast<int>(it - names_.begin());
  }
  /// Whether one binding comes before another as maps of name to text sort: their bound slots compared as (name, text)
  /// pairs in the order of the names.
  bool before(const Bindings& a, const Bindings& b) const {
    const std::size_t n = names_.size();
    for (std::size_t i = 0, j = 0;; ++i, ++j) {
      while (i < n && !a[i]) ++i;
      while (j < n && !b[j]) ++j;
      if (j == n) return false;
      if (i == n) return true;
      if (i != j) return i < j;
      if (*a[i] != *b[j]) return *a[i] < *b[j];
    }
  }
  /// A binding as (name, text) pairs, its bound slots in the order of the names.
  std::vector<std::pair<std::string, std::string>> pairs(const Bindings& bindings) const {
    std::vector<std::pair<std::string, std::string>> out;
    for (std::size_t i = 0; i < names_.size(); ++i)
      if (bindings[i]) out.push_back({names_[i], *bindings[i]});
    return out;
  }

 private:
  void collect(const std::vector<Literal>& body) {
    for (const Literal& l : body)
      for (const Term& t : l.terms)
        if (t.variable) names_.push_back(t.name());
  }

  std::vector<std::string> names_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_VARIABLES_HPP
