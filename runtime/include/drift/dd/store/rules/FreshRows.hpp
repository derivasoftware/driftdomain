#ifndef DRIFTDOMAIN_DD_STORE_RULES_FRESH_ROWS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_FRESH_ROWS_HPP

#include <cstddef>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What one call of a body reads in a pass of a recursive definition, as ds's check::FreshRows says it: not all its
/// definition holds, but the tuples the pass before found, by the order they came in (DS-1015).
struct FreshRows {
  std::size_t literal = 0;  ///< which literal of the body
  std::size_t from = 0;     ///< the first of those tuples
  std::size_t to = 0;       ///< one past the last
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_FRESH_ROWS_HPP
