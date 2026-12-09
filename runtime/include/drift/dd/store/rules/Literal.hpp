#ifndef DRIFTDOMAIN_DD_STORE_RULES_LITERAL_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_LITERAL_HPP

#include <string>
#include <vector>

#include "drift/dd/store/rules/Term.hpp"

#include "drift/dd/store/rules/Part.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// One literal (grammar.js literal), negated or not: `a r b` (a relation), `a is k` (a kind or a flag), `a in b`
/// (containment), `t op t` (=, !=, <, <=, >, >=, matches), `d(a, ...)` (a definition), `arg(k, p, v)`.
struct Literal {
  enum class Form { Relation, Kind, Flag, In, Compare, Call, Arg };  // Flag: `a is w`, w a flag and no kind (Binder)
  Form form = Form::Relation;
  bool negated = false;
  std::string word;          // the relation, the kind, the operator, the definition as written, or arg's parameter
  std::vector<Term> terms;   // in the order written; a call's arguments
  Term definition;           // a call's definition, as a qualified name
  int column = 0;
  Part part;                 // where it is written among its clause's parts (DS-1019)
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_LITERAL_HPP
