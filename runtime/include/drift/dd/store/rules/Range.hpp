#pragma once

#include <string>

#include "drift/dd/store/rules/Term.hpp"

namespace drift::dd::store::rules {

/// One range of a rule's for (grammar.js range): the kind it ranges over, its variable, and the box it is scoped
/// to when it says `in <box>`.
struct Range {
  std::string kind;
  std::string variable;
  bool scoped = false;
  Term scope;
  int column = 0;
};

}  // namespace drift::dd::store::rules
