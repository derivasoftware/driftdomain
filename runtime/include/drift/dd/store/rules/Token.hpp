#ifndef DRIFTDOMAIN_DD_STORE_RULES_TOKEN_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TOKEN_HPP

#include <string>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// One token of a rule's text, as ds's grammar lexes it: a name (letters, digits, _ and inner hyphens), a package
/// prefix (`p@`), a number, a string with its quotes, a punctuation mark, or the end.
struct Token {
  enum class Kind { Name, Prefix, Number, String, Mark, End };
  Kind kind = Kind::End;
  std::string text;
  int column = 0;  // from 1

  bool is(const std::string& mark) const { return kind == Kind::Mark && text == mark; }
  bool word(const std::string& w) const { return kind == Kind::Name && text == w; }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TOKEN_HPP
