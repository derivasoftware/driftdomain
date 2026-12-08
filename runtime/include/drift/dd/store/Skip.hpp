#ifndef DRIFTDOMAIN_DD_STORE_SKIP_HPP
#define DRIFTDOMAIN_DD_STORE_SKIP_HPP

namespace drift {
namespace dd {
namespace store {

/// Thrown when an expression reads an absent value: the rule or check is skipped for that binding.
struct Skip {};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_SKIP_HPP
