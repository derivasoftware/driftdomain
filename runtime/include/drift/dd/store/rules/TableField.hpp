#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLE_FIELD_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLE_FIELD_HPP

#include <string>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// An attribute of a kind, as a rule reads it (Tables): a flag when it is a bool, a closed field when an enum.
struct TableField {
  std::string name;
  bool flag = false;
  bool closed = false;              ///< an enum: only its values can be written
  std::vector<std::string> values;  ///< the enum's values
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLE_FIELD_HPP
