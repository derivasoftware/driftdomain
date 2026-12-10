#ifndef DRIFTDOMAIN_DD_INSTANCE_HPP
#define DRIFTDOMAIN_DD_INSTANCE_HPP

#include <map>
#include <string>
#include <vector>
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
  Json refLocations;  ///< where each ref writes each target, {ref: {target: {file, line}}}; may be empty (DS-1048)
  Json history;
  bool located = false;
  drift::core::finding::Location location;
  std::map<std::string, Json> values;  ///< the attributes written and well typed, or defaulted
  Json clauses;                        ///< a rule's or a definition's clause lines, as the document writes them (DS-1019)
  std::vector<std::string> reopened;   ///< what its writings say differently that cannot add up (DS-955)
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_INSTANCE_HPP
