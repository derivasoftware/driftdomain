#ifndef DRIFTDOMAIN_DD_CHECKTEXT_HPP
#define DRIFTDOMAIN_DD_CHECKTEXT_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// A check of the IR read back as text, a clause a line, for the scene's logic layer (DS-1076): the IR keeps no
/// source text of a check, so each clause is written again from its expressions, in dd's own words.
class CheckText {
 public:
  /// Each clause of a check, its keyword and its text: for, where, never or always, the values, place at, binds,
  /// message.
  static std::vector<std::pair<std::string, std::string>> lines(const Json& check);
  /// An expression of the IR as dd writes it.
  static std::string expression(const Json& e);

 private:
  static std::string binding(const Json& b);
  static std::string literal(const Json& value);
  static std::string call(const Json& e);
  static std::string quantifier(const Json& e);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CHECKTEXT_HPP
