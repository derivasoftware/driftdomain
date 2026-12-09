#ifndef DRIFTDOMAIN_DD_STORE_RULES_PART_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_PART_HPP

#include <string>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// Which part of a formula as written a range or a literal is (DS-1019): its clause's key, and its place among that
/// key's parts, every line of the key counted in the order written; -1 when it is none.
struct Part {
  std::string key;
  int index = -1;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_PART_HPP
