#ifndef DRIFTDOMAIN_DD_DESIGNRULEREADER_HPP
#define DRIFTDOMAIN_DD_DESIGNRULEREADER_HPP

#include <string>

#include "drift/dd/Json.hpp"
#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// DS-1379: a rule of a domain's own design read into the domain document's `rules`: its name, the modules it is written
/// in, its texts, its severity, its ranges under `for`, its literals under `where` and under `holds` or `never`, and
/// where it is written.
class DesignRuleReader {
 public:
  /// ReadError when it has no `for`, or not one claim alone, holds or never.
  static Json rule(const SyntaxTree& tree, TSNode node, const Scope& scope);

  /// A definition, into the document's `definitions`: its parameters and its cases under `if`. ReadError when it has none.
  static Json definition(const SyntaxTree& tree, TSNode node, const Scope& scope);

 private:
  /// A title, a rationale or a note, once each; `whole` says what writes it.
  static void text(const SyntaxTree& tree, TSNode node, const std::string& whole, Json& out);
  static Json ranges(const SyntaxTree& tree, TSNode clause);
  static Json literals(const SyntaxTree& tree, TSNode clause);
  static Json literal(const SyntaxTree& tree, TSNode node);
  /// A term: {"value"}, as written; {"of", "property"}; else {"name"}, a variable, its field or a name of the domain.
  static Json term(const SyntaxTree& tree, TSNode node);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DESIGNRULEREADER_HPP
