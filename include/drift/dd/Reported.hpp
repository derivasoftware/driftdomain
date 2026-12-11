#ifndef DRIFTDOMAIN_DD_REPORTED_HPP
#define DRIFTDOMAIN_DD_REPORTED_HPP

#include <string>
#include <vector>

#include "drift/core/finding/Finding.hpp"

namespace drift {
namespace dd {

/// A finding the engine reports, made by the catalogue, and whether it has a place: an instance the document wrote
/// with no location, and a check with no binding, report none. A domain check's finding also holds the other instances
/// its check bound, by key, in the order of its variables, each once (DS-1083).
struct Reported {
  drift::core::finding::Finding finding;
  bool located = false;
  std::vector<std::string> bound;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_REPORTED_HPP
