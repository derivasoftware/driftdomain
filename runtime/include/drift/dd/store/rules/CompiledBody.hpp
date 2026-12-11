#ifndef DRIFTDOMAIN_DD_STORE_RULES_COMPILED_BODY_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_COMPILED_BODY_HPP

#include <regex>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Literal.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A body's terms read once for the solver: each term's slot (-1 for none), the constant a name stands for, and each
/// match's pattern (with whether the literal has one), and the definition each call applies; with the formula and the
/// body it was compiled from, so the solver never answers another body with it (DS-1113).
struct CompiledBody {
  std::string owner;
  std::vector<Literal> body;
  std::vector<std::vector<int>> slots;
  std::vector<std::vector<const std::string*>> constants;
  std::vector<std::regex> patterns;
  std::vector<bool> patterned;
  std::vector<std::string> calls;  ///< the definition each call applies, resolved once; "" for none
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_COMPILED_BODY_HPP
