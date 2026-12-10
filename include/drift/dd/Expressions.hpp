#ifndef DRIFTDOMAIN_DD_EXPRESSIONS_HPP
#define DRIFTDOMAIN_DD_EXPRESSIONS_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// An expression node to its JSON tree, as dd-ir/0 writes it. A bare name is an enum value when it is one and no
/// attribute, ref or variable in sight is called so; otherwise it is a path.
class Expressions {
 public:
  /// Expressions of `tree` read in `scope`, the variables `bound` besides every attribute and ref name.
  /// With `self` (a rule's instance), a bare name is a path when an attribute or ref of the domain is so named; in a
  /// check there is no instance to read one from, so a bare name is a path only when it is a variable bound; one that
  /// names an attribute or ref, which no variable binds, is refused at its place (DS-1001): it would read as absent.
  /// With `refused`, each refusal is noted there and the reading goes on, so a reader says every one at once.
  Expressions(const SyntaxTree& tree, const Names& names, const Scope& scope, const std::vector<std::string>& bound,
              bool self = true, std::vector<std::string>* refused = nullptr);

  Json of(TSNode node) const;

 private:
  Json logical(TSNode node) const;
  Json negation(TSNode node) const;
  Json comparison(TSNode node) const;
  Json call(TSNode node) const;
  Json wordOrCall(TSNode node) const;
  Json member(TSNode node) const;
  Json quantifier(TSNode node) const;
  Json list(TSNode node) const;
  Json parenthesized(TSNode node) const;
  Json literal(TSNode node) const;
  Json name(TSNode node) const;
  /// A bare name as a path or an enum value, whether or not a variable binds it.
  Json unbound(TSNode node) const;
  Json path(TSNode node) const;
  /// Refuses, at `node`, a bare name read with no instance of its own that names an attribute or ref no variable binds:
  /// noted in `refused_` when there is one, else thrown.
  void bound(TSNode node, const std::string& written) const;

  const SyntaxTree& tree_;
  const Names& names_;
  const Scope& scope_;
  std::set<std::string> paths_;
  bool self_;
  std::string first_;  ///< the first variable bound, which a refusal shows a name read through
  std::vector<std::string>* refused_;  ///< where refusals are noted; none: the first is thrown
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_EXPRESSIONS_HPP
