#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLEVALUES_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLEVALUES_HPP

#include <string>

#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/rules/Tables.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// An attribute's value as written, made what the rules read (DS-960): the engine and a generated store fill Tables'
/// values through it, so the two read a value one way.
class TableValues {
 public:
  /// The value: its text, whether it is a text, a list's members, whether it is true.
  static TableValue of(const Ojson& written) {
    TableValue v;
    v.text = text(written);
    v.quoted = written.is_string();
    v.list = written.is_array();
    if (v.list)
      for (const Ojson& member : written) v.members.push_back(text(member));
    v.isTrue = written.is_boolean() && written.get<bool>();
    return v;
  }
  /// A value's text: a text as it is, anything else as JSON writes it (its keys in the order written).
  static std::string text(const Ojson& value) { return value.is_string() ? value.get<std::string>() : value.dump(); }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLEVALUES_HPP
