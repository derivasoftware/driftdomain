#ifndef DRIFTDOMAIN_DD_KINDREADER_HPP
#define DRIFTDOMAIN_DD_KINDREADER_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Expressions.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// The kinds a domain declares, as dd-ir/0 writes them: entities and traits with their attributes, refs, rules and
/// transitions, and enums. The PoC's conventions hold: an entity with no base is `static`'s, a ref with no base is
/// `about`, an unnamed rule is named after the call it is or `<owner>-<n>`, and a rule with no severity is an error.
class KindReader {
 public:
  explicit KindReader(const Names& names) : names_(names) {}

  Json entity(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  Json trait(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  Json enumeration(const SyntaxTree& tree, TSNode node) const;
  /// A ref's or a relation end's target: an entity or else a trait by its name through the modules; a union `a | b`
  /// is a list of them; `*` is any kind.
  Json target(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  /// A type as written, its arguments in angle brackets.
  std::string typeText(const SyntaxTree& tree, TSNode node) const;
  /// The expressions of `tree` in `scope`, with the variables `bound` in sight; a check's (`self` false) read no
  /// instance's attribute by its bare name.
  Expressions expressions(const SyntaxTree& tree, const Scope& scope, const std::vector<std::string>& bound = {},
                          bool self = true) const;
  /// What the expressions read so far refused, each at its place, in the order read (DS-1001).
  const std::vector<std::string>& refused() const { return refused_; }

  /// An attribute as an entity writes it; a layer's extension reads its attributes so (DS-1004).
  Json attribute(const SyntaxTree& tree, TSNode node, const Scope& scope) const;

 private:
  Json defaultOf(const SyntaxTree& tree, TSNode node) const;
  std::string clause(const SyntaxTree& tree, TSNode node) const;
  std::pair<Json, bool> type(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  Json ref(const SyntaxTree& tree, TSNode node, const Scope& scope) const;
  Json transitions(const SyntaxTree& tree, TSNode node) const;
  Json rule(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::string& owner, int index) const;
  /// The rules in a `{ ... }` block after an attribute or a ref, numbered from 1 after their owner.
  Json rulesOf(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::string& owner) const;
  /// The nodes of `type` under `node`, each read by `read`, in a JSON list.
  template <typename Read>
  static Json each(TSNode node, const char* type, Read read);

  const Names& names_;
  mutable std::vector<std::string> refused_;  ///< the expressions' refusals, said at once by the document's reader
};

template <typename Read>
Json KindReader::each(TSNode node, const char* type, Read read) {
  Json out = Json::array();
  for (const TSNode n : SyntaxTree::named(node, {type})) out.push_back(read(n));
  return out;
}

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_KINDREADER_HPP
