#pragma once

#include <set>
#include <string>

namespace drift::dd::store::rules {

/// A field as the kinds of the language declare it: whether any does, whether every one that does closes it to its
/// values (an enum), and those values.
struct FieldSpec {
  bool declared = false;
  bool closed = false;
  std::set<std::string> values;
};

}  // namespace drift::dd::store::rules
