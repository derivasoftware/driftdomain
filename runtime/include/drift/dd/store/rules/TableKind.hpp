#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLE_KIND_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLE_KIND_HPP

#include <map>
#include <string>
#include <vector>
#include "drift/dd/store/rules/TableField.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A kind (Tables): its short name, its parent (-1 for none), its attributes and its refs by name.
struct TableKind {
  std::string word;  ///< logic.rule -> rule
  int parent = -1;
  std::vector<TableField> attributes;
  std::map<std::string, int> refs;  ///< a ref it has -> its place in Tables::refs
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLE_KIND_HPP
