#ifndef DRIFTDOMAIN_DD_STORE_RULES_SEARCH_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_SEARCH_HPP

#include <string>
#include <vector>

#include "drift/dd/store/rules/CompiledBody.hpp"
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
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_SEARCH_HPP
