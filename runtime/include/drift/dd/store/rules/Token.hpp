#pragma once

#include <string>

namespace drift::dd::store::rules {

/// One token of a rule's text, as ds's grammar lexes it: a name (letters, digits, _ and inner hyphens), a package
/// prefix (`p@`), a number, a string with its quotes, a punctuation mark, or the end.
struct Token {
  enum class Kind { Name, Prefix, Number, String, Mark, End };
  Kind kind = Kind::End;
  std::string text;
  int column = 0;  // from 1

  bool is(const char* mark) const { return kind == Kind::Mark && text == mark; }
  bool word(const char* w) const { return kind == Kind::Name && text == w; }
};

}  // namespace drift::dd::store::rules
