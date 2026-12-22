#ifndef DRIFTDOMAIN_DD_DIAGNOSTICLOGIC_HPP
#define DRIFTDOMAIN_DD_DIAGNOSTICLOGIC_HPP

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// A definition of a domain, where it is written.
struct DefinedRelation {
  const SyntaxTree* tree;
  TSNode node;
  Scope scope;
};

/// What a literal is, once its variables are known: a binding of one more, or a condition.
struct LogicStep {
  std::string variable;  ///< "" for a condition
  std::string kind;
  Json written;          ///< the binding {"var", "in" | "entity"}, or the condition
};

/// Where a literal is read: its file, its modules and the definition it is in.
struct LogicReading {
  const SyntaxTree& tree;
  const Scope& scope;
  std::string definition;  ///< the one being read; "" in a diagnostic
};

/// DS-1379: the literals of a diagnostic's case, DriftSpec's over a domain's instances, as the expressions a check
/// has, so that dd's engine and every generated face read the one translation: a literal that brings a variable is a
/// binding of the check or an any(...), one that brings none a condition, the rest joined by and; a definition is a
/// predicate over the kinds it is applied to, its cases joined by or.
class DiagnosticLogic {
 public:
  /// Of `trees`, which outlive it.
  DiagnosticLogic(const std::vector<SyntaxTree>& trees, const Names& names);

  /// The where, holds and never of a diagnostic's case into `out`, a check's: its `for` grows with the variables its
  /// where brings, and with its never's when what the finding says reads one, a finding of each answer. `out_bound`
  /// gets those variables. ReadError, at its place, for what cannot be read.
  void read(const SyntaxTree& tree, TSNode node, const Scope& scope, Json& out, std::vector<std::string>& out_bound);
  /// The predicates of a domain that its diagnostics applied, in the order first applied; ReadError when a definition
  /// negates itself.
  Json predicates(const std::string& domain) const;

 private:
  /// The variables in sight, each with its kind; "" when it is not known.
  using Kinds = std::map<std::string, std::string>;

  /// The definitions, refs and parents of the trees, gathered at the first diagnostic: a domain of none pays nothing.
  void index();
  static std::vector<TSNode> literals(TSNode clause);
  /// The literals in an order that has each variable bound before it is read, `kinds` grown with what they bind.
  std::vector<LogicStep> steps(const LogicReading& at, std::vector<TSNode> literals, Kinds& kinds);
  /// One literal, or false when it reads a variable not bound yet.
  bool step(const LogicReading& at, TSNode literal, Kinds& kinds, LogicStep& out);
  bool relation(const LogicReading& at, TSNode atom, Kinds& kinds, LogicStep& out) const;
  bool is(const LogicReading& at, TSNode atom, Kinds& kinds, LogicStep& out) const;
  bool among(const LogicReading& at, TSNode atom, Kinds& kinds, LogicStep& out) const;
  bool compare(const LogicReading& at, TSNode atom, const Kinds& kinds, LogicStep& out) const;
  bool call(const LogicReading& at, TSNode atom, const Kinds& kinds, bool negated, LogicStep& out);
  /// The predicate of a definition over those kinds, read the first time it is applied to them.
  std::string applied(const LogicReading& at, TSNode atom, const std::string& name, const std::vector<std::string>& kinds, bool negated);
  /// Some answer of the steps from `first`: their conditions, each binding an any over the rest.
  static Json some(const std::vector<LogicStep>& steps, std::size_t first);
  static Json joined(const char* op, Json left, Json right);
  /// A term or a function's call as an expression; false when it reads a variable not bound.
  bool operand(const LogicReading& at, TSNode node, const Kinds& kinds, Json& out) const;
  static Json path(const std::string& dotted);
  /// The kind a ref or an inverse of a kind leads to, "" when several or not known.
  std::string target(const std::string& kind, const std::string& relation) const;
  [[noreturn]] static void refuse(const LogicReading& at, TSNode node, const std::string& what);

  const std::vector<SyntaxTree>& trees_;
  const Names& names_;
  bool indexed_ = false;
  std::map<std::string, DefinedRelation> definitions_;                                          ///< by domain and name
  std::map<std::string, std::set<std::pair<std::string, std::string>>> relations_;      ///< by name: from and to
  std::map<std::string, std::string> parents_;
  std::map<std::string, std::map<std::string, std::string>> named_;                     ///< by definition, kinds to its predicate
  std::map<std::string, Json> predicates_;                                              ///< by domain
  std::map<std::string, std::vector<std::pair<std::string, bool>>> applies_;            ///< a definition, those it applies, negated or not
  std::map<std::string, std::string> places_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DIAGNOSTICLOGIC_HPP
