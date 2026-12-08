#ifndef DRIFTDOMAIN_DD_STORE_RULES_SYNTAX_ERROR_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_SYNTAX_ERROR_HPP

#include <stdexcept>
#include <string>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A rule's or a definition's text that ds's grammar does not read (grammar.js, rule_* and definition_case): what
/// was met, and where in the text, counted from 1.
class SyntaxError : public std::runtime_error {
 public:
  SyntaxError(const std::string& what, int column) : std::runtime_error(what), column(column) {}
  int column;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_SYNTAX_ERROR_HPP
