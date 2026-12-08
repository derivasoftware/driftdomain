#ifndef DRIFTDOMAIN_DD_STORE_RULES_PARSER_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_PARSER_HPP

#include <string>
#include <vector>

#include "drift/dd/store/rules/Lexer.hpp"
#include "drift/dd/store/rules/Literal.hpp"
#include "drift/dd/store/rules/Range.hpp"
#include "drift/dd/store/rules/SyntaxError.hpp"
#include "drift/dd/store/rules/Term.hpp"
#include "drift/dd/store/rules/Token.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A rule's and a definition's text read as ds's grammar reads it (grammar.js rule_for, range, _literals, literal,
/// the atoms and _term), from the fields ds export writes: a for's ranges, a where's, a holds' or a never's
/// literals, a definition's if cases. ds export joins the lines of one field with `;`: lines of a for or a where are
/// all of them (and), lines of an if are its cases (or). What the grammar does not read is a SyntaxError.
class Parser {
 public:
  static std::vector<Range> ranges(const std::string& text) {
    Parser p(text);
    std::vector<Range> out{p.range()};
    while (p.separator()) out.push_back(p.range());
    p.end();
    return out;
  }

  static std::vector<Literal> literals(const std::string& text) {
    Parser p(text);
    std::vector<Literal> out{p.literal()};
    while (p.separator()) out.push_back(p.literal());
    p.end();
    return out;
  }

  static std::vector<std::vector<Literal>> cases(const std::string& text) {
    Parser p(text);
    std::vector<std::vector<Literal>> out{{p.literal()}};
    while (true) {
      if (p.at().is(",")) {
        ++p.i_;
        out.back().push_back(p.literal());
      } else if (p.at().is(";")) {
        ++p.i_;
        out.push_back({p.literal()});
      } else {
        break;
      }
    }
    p.end();
    return out;
  }

 private:
  explicit Parser(const std::string& text) : tokens_(Lexer::of(text)) {}

  const Token& at(std::size_t ahead = 0) const {
    return tokens_[i_ + ahead < tokens_.size() ? i_ + ahead : tokens_.size() - 1];
  }
  [[noreturn]] void unexpected() const {
    const Token& t = at();
    throw SyntaxError(t.kind == Token::Kind::End ? "unexpected end" : "unexpected `" + t.text + "`", t.column);
  }
  void expect(const std::string& mark) {
    if (!at().is(mark)) unexpected();
    ++i_;
  }
  std::string name() {
    if (at().kind != Token::Kind::Name) unexpected();
    return tokens_[i_++].text;
  }
  bool separator() {
    if (!at().is(",") && !at().is(";")) return false;
    ++i_;
    return true;
  }
  void end() const {
    if (at().kind != Token::Kind::End) unexpected();
  }

  // range: kind variable [in qualified_name]
  Range range() {
    Range r;
    r.column = at().column;
    r.kind = name();
    r.variable = name();
    if (at().word("in")) {
      ++i_;
      r.scoped = true;
      r.scope = qualified();
    }
    return r;
  }

  // qualified_name: package_prefix* name (:: (name | *))*
  Term qualified() {
    Term t;
    t.column = at().column;
    while (at().kind == Token::Kind::Prefix) t.packages.push_back(tokens_[i_++].text);
    t.parts.push_back(name());
    while (at().is("::")) {
      ++i_;
      if (at().is("*")) {
        ++i_;
        t.parts.push_back("*");
      } else {
        t.parts.push_back(name());
      }
    }
    for (const std::string& p : t.packages) t.text += p + "@";
    for (std::size_t k = 0; k < t.parts.size(); ++k) t.text += (k ? "::" : "") + t.parts[k];
    t.variable = t.bare();  // a bare name is a variable; an entity is always written qualified (ds's FormulaBinder)
    return t;
  }

  static bool property(const Token& t) { return t.word("name") || t.word("id") || t.word("kind"); }

  // _term: property_term | field_term | boolean | qualified_name | number | string. Where a term starts, ds's grammar
  // takes name, id and kind for a property and true and false for a boolean, whatever follows (tree-sitter's keyword
  // extraction): `id in c` and `kind.x` do not read. Anywhere else a keyword is a name like any other.
  Term term() {
    const Token& t = at();
    if (property(t)) return propertyTerm();
    if (t.word("true") || t.word("false")) return single(Term::Form::Boolean);
    if (t.kind == Token::Kind::Number) return single(Term::Form::Number);
    if (t.kind == Token::Kind::String) return single(Term::Form::String);
    if (t.kind == Token::Kind::Name && at(1).is(".")) return fieldTerm();
    return qualified();
  }

  Term single(Term::Form form) {
    Term t;
    t.form = form;
    t.text = at().text;
    t.column = at().column;
    ++i_;
    return t;
  }

  Term propertyTerm() {
    Term t;
    t.form = Term::Form::Property;
    t.variable = true;
    t.column = at().column;
    t.member = name();
    expect("(");
    t.of = name();
    expect(")");
    t.text = t.member + "(" + t.of + ")";
    return t;
  }

  Term fieldTerm() {
    Term t;
    t.form = Term::Form::Field;
    t.variable = true;
    t.column = at().column;
    t.of = name();
    expect(".");
    t.member = name();
    t.text = t.of + "." + t.member;
    return t;
  }

  static bool comparison(const Token& t) {
    return t.is("=") || t.is("!=") || t.is("<") || t.is("<=") || t.is(">") || t.is(">=") || t.word("matches");
  }

  // literal: [not] (relation_atom | kind_atom | in_atom | compare_atom | call_atom | arg_atom)
  Literal literal() {
    Literal l;
    l.column = at().column;
    if (at().word("not")) {
      l.negated = true;
      ++i_;
    }
    if (at().word("arg")) return arg(l);  // a keyword where a literal starts, as not is
    const bool named = at().kind == Token::Kind::Name || at().kind == Token::Kind::Prefix;
    l.terms.push_back(term());
    if (named && l.terms[0].form == Term::Form::Name && at().is("(")) return call(l);
    return atom(l);
  }

  Literal atom(Literal& l) {
    const bool named = l.terms[0].form == Term::Form::Name;  // only a qualified name relates, is or is in
    if (comparison(at())) {
      l.form = Literal::Form::Compare;
      l.word = tokens_[i_++].text;
      l.terms.push_back(term());
    } else if (named && at().word("is")) {
      ++i_;
      l.form = Literal::Form::Kind;
      l.word = name();
    } else if (named && at().word("in")) {
      ++i_;
      l.form = Literal::Form::In;
      l.terms.push_back(qualified());
    } else if (named && at().kind == Token::Kind::Name) {
      l.form = Literal::Form::Relation;
      l.word = name();
      l.terms.push_back(qualified());
    } else {
      unexpected();
    }
    return l;
  }

  // call_atom: qualified_name ( qualified_name {, qualified_name} )
  Literal call(Literal& l) {
    l.form = Literal::Form::Call;
    l.definition = l.terms[0];
    l.word = l.definition.text;
    l.terms.clear();
    expect("(");
    l.terms.push_back(qualified());
    while (at().is(",")) {
      ++i_;
      l.terms.push_back(qualified());
    }
    expect(")");
    return l;
  }

  // arg_atom: arg ( qualified_name , name , _term )
  Literal arg(Literal& l) {
    l.form = Literal::Form::Arg;
    ++i_;
    expect("(");
    l.terms.push_back(qualified());
    expect(",");
    l.word = name();
    expect(",");
    l.terms.push_back(term());
    expect(")");
    return l;
  }

  std::vector<Token> tokens_;
  std::size_t i_ = 0;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_PARSER_HPP
