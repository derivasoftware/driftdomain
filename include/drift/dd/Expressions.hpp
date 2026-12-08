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
  Expressions(const SyntaxTree& tree, const Names& names, const Scope& scope, const std::vector<std::string>& bound);

  Json of(TSNode node) const;

 private:
  Json logical(TSNode node) const;
  Json negation(TSNode node) const;
  Json comparison(TSNode node) const;
  Json call(TSNode node) const;
  Json first(TSNode node) const;
  Json member(TSNode node) const;
  Json quantifier(TSNode node) const;
  Json list(TSNode node) const;
  Json parenthesized(TSNode node) const;
  Json literal(TSNode node) const;
  Json name(TSNode node) const;
  Json path(TSNode node) const;

  const SyntaxTree& tree_;
  const Names& names_;
  const Scope& scope_;
  std::set<std::string> paths_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_EXPRESSIONS_HPP
