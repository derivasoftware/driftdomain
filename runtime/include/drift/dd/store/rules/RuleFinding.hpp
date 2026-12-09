#ifndef DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RULE_FINDING_HPP

#include <string>
#include <utility>

#include "drift/dd/store/rules/ClausePlace.hpp"
#include "drift/dd/store/rules/Part.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What the rule language finds of a rule or a definition, as ds says it: its code, the formula it is about, and the
/// message, which starts with that formula's id.
struct RuleFinding {
  RuleFinding() = default;
  /// Said with what it is about only, or also where it sits: every member named or defaulted, none left out of a brace.
  RuleFinding(std::string code_, std::string subject_, std::string message_, std::string at_ = "", Part part_ = {})
      : code(std::move(code_)), subject(std::move(subject_)), message(std::move(message_)), at(std::move(at_)),
        part(std::move(part_)) {}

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
