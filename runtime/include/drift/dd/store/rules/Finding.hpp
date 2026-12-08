#pragma once

#include <string>

namespace drift::dd::store::rules {

/// What the rule language finds of a rule or a definition, as ds says it: its code, the formula it is about, and the
/// message, which starts with that formula's id.
struct Finding {
  std::string code;
  std::string subject;
  std::string message;
};

}  // namespace drift::dd::store::rules
