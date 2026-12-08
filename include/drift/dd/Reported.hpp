#ifndef DRIFTDOMAIN_DD_REPORTED_HPP
#define DRIFTDOMAIN_DD_REPORTED_HPP

#include "drift/core/finding/Finding.hpp"

namespace drift {
namespace dd {

/// A finding the engine reports, made by the catalogue, and whether it has a place: an instance the document wrote
/// with no location, and a check with no binding, report none.
struct Reported {
  drift::core::finding::Finding finding;
  bool located = false;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_REPORTED_HPP
