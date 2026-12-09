#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLE_VALUE_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLE_VALUE_HPP

#include <string>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// An attribute's value as written (Tables): its text (a text as it is, anything else as JSON writes it), whether it is
/// a text, a list's members each as such a text, and whether it is true.
struct TableValue {
  std::string text;
  bool quoted = false;  ///< written as a text (a string), not a number, a bool or a list
  bool list = false;
  std::vector<std::string> members;
  bool isTrue = false;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLE_VALUE_HPP
