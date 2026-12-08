#ifndef DRIFTDOMAIN_DD_STORE_RULES_LEXER_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_LEXER_HPP

#include <cctype>
#include <string>
#include <vector>

#include "drift/dd/store/rules/SyntaxError.hpp"
#include "drift/dd/store/rules/Token.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A rule's text as ds's grammar lexes it (grammar.js: NAME, package_prefix, number, string, and the marks a rule
/// writes); spaces and tabs between tokens, `;` between the lines ds export joins.
class Lexer {
 public:
  /// The tokens of `text`, ended by an End token; a character no token starts with is a SyntaxError.
  static std::vector<Token> of(const std::string& text) {
    std::vector<Token> out;
    std::size_t i = 0;
    while (true) {
      while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
      if (i >= text.size()) break;
      out.push_back(next(text, i));
    }
    out.push_back({Token::Kind::End, "", static_cast<int>(text.size()) + 1});
    return out;
  }

 private:
  static bool head(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
  static bool tail(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

  static Token next(const std::string& t, std::size_t& i) {
    const int column = static_cast<int>(i) + 1;
    const char c = t[i];
    if (head(c)) return name(t, i, column);
    if (std::isdigit(static_cast<unsigned char>(c)) ||
        (c == '-' && i + 1 < t.size() && std::isdigit(static_cast<unsigned char>(t[i + 1]))))
      return number(t, i, column);
    if (c == '"') return string(t, i, column);
    return mark(t, i, column);
  }

  // NAME = [A-Za-z_][A-Za-z0-9_]*(-[A-Za-z0-9_]+)*, and NAME@ a package prefix
  static Token name(const std::string& t, std::size_t& i, int column) {
    const std::size_t from = i;
    while (i < t.size() && tail(t[i])) ++i;
    while (i + 1 < t.size() && t[i] == '-' && tail(t[i + 1])) {
      ++i;
      while (i < t.size() && tail(t[i])) ++i;
    }
    if (i < t.size() && t[i] == '@') return {Token::Kind::Prefix, t.substr(from, ++i - from - 1), column};
    return {Token::Kind::Name, t.substr(from, i - from), column};
  }

  // -?[0-9]+(\.[0-9]+)?
  static Token number(const std::string& t, std::size_t& i, int column) {
    const std::size_t from = i;
    if (t[i] == '-') ++i;
    while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) ++i;
    if (i + 1 < t.size() && t[i] == '.' && std::isdigit(static_cast<unsigned char>(t[i + 1]))) {
      ++i;
      while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) ++i;
    }
    return {Token::Kind::Number, t.substr(from, i - from), column};
  }

  // "[^"\n]*"
  static Token string(const std::string& t, std::size_t& i, int column) {
    const std::size_t close = t.find('"', i + 1);
    if (close == std::string::npos) throw SyntaxError("an unclosed string", column);
    const std::size_t from = i;
    i = close + 1;
    return {Token::Kind::String, t.substr(from, i - from), column};
  }

  static Token mark(const std::string& t, std::size_t& i, int column) {
    static const char* const kTwo[] = {"::", "!=", "<=", ">="};
    for (const char* m : kTwo)
      if (t.compare(i, 2, m) == 0) {
        i += 2;
        return {Token::Kind::Mark, m, column};
      }
    static const std::string kOne = "(),.=<>*;";
    if (kOne.find(t[i]) == std::string::npos)
      throw SyntaxError(std::string("unexpected `") + t[i] + "`", column);
    return {Token::Kind::Mark, std::string(1, t[i++]), column};
  }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_LEXER_HPP
