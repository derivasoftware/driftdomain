#ifndef DRIFTDOMAIN_DD_STORE_RULES_SEARCH_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_SEARCH_HPP

#include <string>
#include <vector>

#include "drift/dd/store/rules/CompiledBody.hpp"
#include "drift/dd/store/rules/DistinctAnswers.hpp"
#include "drift/dd/store/rules/FreshRows.hpp"
#include "drift/dd/store/rules/Literal.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// One solve under way: the body, compiled, the literals done, the binding it extends and undoes, whether the first
/// answer is enough, and the answers found.
struct Search {
  const std::vector<Literal>& body;
  const CompiledBody& compiled;
  std::vector<bool>& done;
  std::vector<const std::string*>& bindings;
  bool first;
  std::vector<std::vector<const std::string*>>& out;
  bool selective = false;              ///< the order of the answers is free: the cheapest ready literal next (DS-1015)
  DistinctAnswers* distinct = nullptr;  ///< one answer for each tuple of some slots, no other way to it walked
  const FreshRows* fresh = nullptr;     ///< a recursive pass: one call reads what the pass before found
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_SEARCH_HPP
