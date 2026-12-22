#ifndef DRIFTDOMAIN_DD_CHECKREADER_HPP
#define DRIFTDOMAIN_DD_CHECKREADER_HPP

#include <string>
#include <vector>

#include "drift/dd/DiagnosticLogic.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/KindReader.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// A domain's check and its predicates, as dd-ir/0 writes them: what it is for (a kind's instances, the groups of a
/// kind by a key, the cycles of a ref, the members of a collection), where it holds, what it asserts and what it says.
class CheckReader {
 public:
  CheckReader(const Names& names, const KindReader& kinds, DiagnosticLogic& logic) : names_(names), kinds_(kinds), logic_(logic) {}

  Json check(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  /// A diagnostic's case (DS-1379), as a check of its code; its severity is empty when the diagnostic writes none here,
  /// for the document's reader to take from where the code is declared. Null for a diagnostic with no case.
  Json diagnosticCase(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  Json predicate(const SyntaxTree& tree, TSNode node, const Scope& scope) const;

 private:
  /// What a check and a diagnostic's case write alike: the bindings, the clauses and the place.
  Json logic(const SyntaxTree& tree, TSNode node, const Scope& scope, Json out) const;
  /// One binding of a check; null for a child that is none. Its expressions see the variables bound before it.
  Json binding(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::vector<std::string>& before) const;
  /// The kind a binding names, through the modules.
  std::string kindOf(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  Json groups(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::vector<std::string>& before) const;
  /// The parts of a check after its bindings: where, assert, subject, place, binds, values, message, fix.
  void tail(const SyntaxTree& tree, TSNode node, const Expressions& exprs, Json& out) const;
  /// Its clauses after for in their order, each once: where, never/always, values, report at, place at, binds, message,
  /// fix; else a ReadError naming the clause, as the grammar's seq of optionals refused it (DS-1054).
  static void clauses(const SyntaxTree& tree, TSNode node);
  /// What the node is, as a message names it: check W-X, diagnostic W-X.
  static std::string said(const SyntaxTree& tree, TSNode node);
  /// A clause's place in that order, by the keyword it begins with; -1 for any other token.
  static int rank(const std::string& keyword);

  const Names& names_;
  const KindReader& kinds_;
  DiagnosticLogic& logic_;  ///< what the literals of a diagnostic say (DS-1379)
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CHECKREADER_HPP
