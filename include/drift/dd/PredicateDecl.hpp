#ifndef DRIFTDOMAIN_DD_PREDICATEDECL_HPP
#define DRIFTDOMAIN_DD_PREDICATEDECL_HPP

#include <string>
#include <utility>
#include <vector>
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// A domain's predicate, callable in its checks; a call back into itself reads as false.
struct PredicateDecl {
  std::string name;
  std::vector<std::pair<std::string, int>> params;  ///< (variable, kind id)
  Json expr;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PREDICATEDECL_HPP
