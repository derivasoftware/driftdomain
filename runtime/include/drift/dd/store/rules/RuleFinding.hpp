#ifndef DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP

#include <string>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What the rule language finds of a rule or a definition, as ds says it: its code, the formula it is about, and the
/// message, which starts with that formula's id.
struct RuleFinding {
  std::string code;
  std::string subject;
  std::string message;
  std::string at;  ///< where it sits: what breaks the rule, the first thing it ranges over; "" for the subject (DS-1016)
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP
