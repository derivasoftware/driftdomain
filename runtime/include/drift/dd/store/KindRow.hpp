#ifndef DRIFTDOMAIN_DD_STORE_KINDROW_HPP
#define DRIFTDOMAIN_DD_STORE_KINDROW_HPP

#include <string>

namespace drift {
namespace dd {
namespace store {

/// A kind as a generated store lists it, at its id's place (DS-1363).
struct KindRow {
  std::string qname;
  int parent;     ///< its parent's id, -1 when that is a base of the core
  bool abstract;  ///< no instance is of it, only of a kind derived from it
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_KINDROW_HPP
