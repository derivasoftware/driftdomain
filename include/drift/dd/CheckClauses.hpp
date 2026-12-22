#ifndef DRIFTDOMAIN_DD_CHECKCLAUSES_HPP
#define DRIFTDOMAIN_DD_CHECKCLAUSES_HPP

#include <cstddef>
#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// A check's clauses as its .dd file writes them, for a tool that shows its logic (DS-1374): the source text of each,
/// where CheckText writes them again from the IR.
class CheckClauses {
 public:
  /// Each clause of the check `node` as [word, text], in the order written: check with its code and severity, then for,
  /// where, never or always, values, report at, place at, binds, message and fix, those it writes.
  static Json of(const SyntaxTree& tree, TSNode node);
  /// Each clause of the rule `node` of an entity, a trait or a member of one (DS-1375): rule with its name and severity,
  /// then when and then, or holds for the one condition it writes with no word before it, and message.
  static Json ofRule(const SyntaxTree& tree, TSNode node);

  /// A check's or a diagnostic's children, those of a where, a holds or a never clause in the clause's place.
  static std::vector<TSNode> tokens(TSNode node);

 private:
  /// Whether a token of a check begins a clause.
  static bool begins(const std::string& token);
  /// A clause's text in its check's source, from byte `start`, where its word ends, to `end`: each line after the first
  /// without the indentation of the line the clause begins on (at `from`), so they keep their places under each other.
  /// `column` is where the check itself begins on its line.
  static std::string between(const std::string& check, std::size_t column, std::size_t from, std::size_t start, std::size_t end);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CHECKCLAUSES_HPP
