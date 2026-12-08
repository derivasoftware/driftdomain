#pragma once

#include <stdexcept>
#include <string>

namespace drift::dd::store::rules {

/// A rule's or a definition's text that ds's grammar does not read (grammar.js, rule_* and definition_case): what
/// was met, and where in the text, counted from 1.
class SyntaxError : public std::runtime_error {
 public:
  SyntaxError(const std::string& what, int column) : std::runtime_error(what), column(column) {}
  int column;
};

}  // namespace drift::dd::store::rules
