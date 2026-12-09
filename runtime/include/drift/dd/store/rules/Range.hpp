#ifndef DRIFTDOMAIN_DD_STORE_RULES_RANGE_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RANGE_HPP

#include <string>

#include "drift/dd/store/rules/Term.hpp"

#include "drift/dd/store/rules/Part.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// One range of a rule's for (grammar.js range): the kind it ranges over, its variable, and the box it is scoped
/// to when it says `in <box>`.
struct Range {
  std::string kind;
  std::string variable;
  bool scoped = false;
  Term scope;
  int column = 0;
  Part part;  // where it is written among the for's parts (DS-1019)
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_RANGE_HPP
