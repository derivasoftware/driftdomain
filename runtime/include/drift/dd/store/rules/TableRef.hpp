#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLE_REF_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLE_REF_HPP

#include <string>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A ref (Tables): its name, its inverse ("" for none), whether its base is contains, what it may join.
struct TableRef {
  std::string name;
  std::string inverse;
  bool contains = false;
  bool anyKind = false;      ///< `*`: anything can stand at its end
  std::vector<int> targets;  ///< the kinds its end names that are loaded
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLE_REF_HPP
