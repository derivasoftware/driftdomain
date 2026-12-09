#ifndef DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP

#include <string>

#include "drift/dd/store/rules/ClausePlace.hpp"
#include "drift/dd/store/rules/Part.hpp"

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
  Part part;           ///< or the range or literal it is about, as ds's RuleValidator places it (DS-1019)
  ClausePlace place;   ///< that part's place, when the document writes its clauses; else no file
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP
