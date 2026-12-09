#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLE_INSTANCE_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLE_INSTANCE_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>
#include "drift/dd/store/rules/TableValue.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// An instance (Tables): its name, its kind (-1 when no loaded domain declares it), its attributes as written, and the
/// targets each ref it writes resolves to, places in Tables::instances: the refs in the order the instance writes them,
/// each one's targets in the order written.
struct TableInstance {
  std::string name;
  int kind = -1;
  std::map<std::string, TableValue> attributes;
  std::vector<std::pair<std::string, std::vector<int>>> refs;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLE_INSTANCE_HPP
