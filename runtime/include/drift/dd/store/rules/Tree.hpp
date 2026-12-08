#ifndef DRIFTDOMAIN_DD_STORE_RULES_TREE_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TREE_HPP

#include <string>
#include <vector>

#include "drift/dd/store/rules/Literal.hpp"
#include "drift/dd/store/rules/Range.hpp"
#include "drift/dd/store/rules/Term.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What the parser read, written as tree-sitter writes ds's parse tree (its named nodes, on one line): the round trip
/// that holds this parser to ds's grammar corpus (grammar/test/corpus) so the two grammars cannot drift silently.
class Tree {
 public:
  /// `for` → (rule_for (range ...) ...)
  static std::string of(const std::vector<Range>& ranges) {
    std::string out = "(rule_for";
    for (const Range& r : ranges)
      out += " (range (name) (name)" + (r.scoped ? " " + of(r.scope) : std::string()) + ")";
    return out + ")";
  }

  /// `where`, `holds`, `never` or a definition's `if` (`clause` names its node) → (rule_where (literal ...) ...)
  static std::string of(const std::string& clause, const std::vector<Literal>& literals) {
    std::string out = "(" + clause;
    for (const Literal& l : literals) out += " (literal " + of(l) + ")";
    return out + ")";
  }

  static std::string of(const Literal& l) {
    switch (l.form) {
      case Literal::Form::Relation: return "(relation_atom " + of(l.terms[0]) + " (name) " + of(l.terms[1]) + ")";
      case Literal::Form::Kind:
      case Literal::Form::Flag: return "(kind_atom " + of(l.terms[0]) + " (name))";
      case Literal::Form::In: return "(in_atom " + of(l.terms[0]) + " " + of(l.terms[1]) + ")";
      case Literal::Form::Compare: return "(compare_atom " + of(l.terms[0]) + " " + of(l.terms[1]) + ")";
      case Literal::Form::Arg: return "(arg_atom " + of(l.terms[0]) + " (name) " + of(l.terms[1]) + ")";
      case Literal::Form::Call: break;
    }
    std::string out = "(call_atom " + of(l.definition);
    for (const Term& t : l.terms) out += " " + of(t);
    return out + ")";
  }

  static std::string of(const Term& t) {
    switch (t.form) {
      case Term::Form::Field: return "(field_term (name) (name))";
      case Term::Form::Property: return "(property_term (name))";
      case Term::Form::Boolean: return "(boolean)";
      case Term::Form::Number: return "(number)";
      case Term::Form::String: return "(string)";
      case Term::Form::Name: break;
    }
    std::string out = "(qualified_name";
    for (std::size_t k = 0; k < t.packages.size(); ++k) out += " (package_prefix)";
    for (const std::string& p : t.parts)
      if (p != "*") out += " (name)";
    return out + ")";
  }

};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TREE_HPP
