#ifndef DRIFTDOMAIN_DD_STORE_RULES_FIELD_SPEC_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_FIELD_SPEC_HPP

#include <set>
#include <string>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A field as the kinds of the language declare it: whether any does, whether every one that does closes it to its
/// values (an enum), and those values.
struct FieldSpec {
  bool declared = false;
  bool closed = false;
  std::set<std::string> values;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_FIELD_SPEC_HPP
