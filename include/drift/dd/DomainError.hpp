#ifndef DRIFTDOMAIN_DD_DOMAINERROR_HPP
#define DRIFTDOMAIN_DD_DOMAINERROR_HPP

#include <string>

#include "drift/core/finding/Location.hpp"

namespace drift {
namespace dd {

/// What is wrong in a domain, at its place.
struct DomainError {
  drift::core::finding::Location location;
  std::string said;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DOMAINERROR_HPP
