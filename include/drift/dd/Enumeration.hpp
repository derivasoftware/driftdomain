#ifndef DRIFTDOMAIN_DD_ENUMERATION_HPP
#define DRIFTDOMAIN_DD_ENUMERATION_HPP

#include <string>
#include <vector>

#include "drift/core/finding/Location.hpp"

namespace drift {
namespace dd {

/// An enum of a domain or a trait, as the engine holds it.
struct Enumeration {
  std::string name;
  std::vector<std::string> values;  ///< in the order declared, which is the order they compare in
  int domain = -1;                  ///< the domain that declares it; -1 when a trait does
  std::string trait = {};           ///< the trait that declares it; empty when a domain does
  drift::core::finding::Location location = {};  ///< where it is written; no file when the document does not say

  /// The place of `value`, or -1 when it is none of the values.
  int indexOf(const std::string& value) const;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_ENUMERATION_HPP
