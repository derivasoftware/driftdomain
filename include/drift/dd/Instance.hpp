#ifndef DRIFTDOMAIN_DD_INSTANCE_HPP
#define DRIFTDOMAIN_DD_INSTANCE_HPP

#include <map>
#include <string>
#include "drift/core/finding/Location.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// An instance of the workspace, as written and with its effective values.
struct Instance {
  int kind = -1;  ///< -1: of a kind no loaded domain declares
  std::string kindText;
  std::string name;
  std::string qualified;  ///< domain:name
  int domain = -1;
  Json attributes;
  Json refs;
  Json history;
  bool located = false;
  drift::core::finding::Location location;
  std::map<std::string, Json> values;  ///< the attributes written and well typed, or defaulted
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_INSTANCE_HPP
