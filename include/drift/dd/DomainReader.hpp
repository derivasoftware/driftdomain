#ifndef DRIFTDOMAIN_DD_DOMAINREADER_HPP
#define DRIFTDOMAIN_DD_DOMAINREADER_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/CheckReader.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/KindReader.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// One `domain` block, or one `layer`, as dd-ir/0 writes it: a domain's items in the order written, a module's with
/// its modules, and the other domains it uses (those its qualified names name). Its `order` lists are kept, by
/// domain, for the document to apply over every file.
class DomainReader {
 public:
  DomainReader(const Names& names, DiagnosticLogic& logic);
  /// What the checks read so far refused, each at its place (DS-1001).
  const std::vector<std::string>& refused() const { return kinds_.refused(); }

  Json domain(const SyntaxTree& tree, TSNode node);
  Json layer(const SyntaxTree& tree, TSNode node) const;
  /// Each domain's `order` entries read so far: the entity's name and where it is written.
  const std::map<std::string, std::vector<std::pair<std::string, std::string>>>& orders() const { return orders_; }

 private:
  using Item = void (DomainReader::*)(const SyntaxTree&, TSNode, Json&, const Scope&);

  void items(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void module(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void entity(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void enumeration(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void trait(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void check(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  /// A code of the domain, when its severity is written here, and a case of it, when it has a body (DS-1379).
  void diagnostic(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void domainRule(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void definition(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void relationItem(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void typeAlias(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void rename(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void predicate(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void severity(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void order(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void code(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  /// A semantic group of the domain's entities, its name the domain's whatever module it is written in (DS-1376).
  void tag(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  void words(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope);
  /// A relation of a layer or (PROVISIONAL) of a domain; an end with no cardinality leaves `many` out. With no base
  /// written, a layer's relation is `about` and a domain's is its own.
  Json relation(const SyntaxTree& tree, TSNode node, const Scope& scope, bool ownBase) const;
  /// A words key: an entity's name through the modules, or as written.
  std::string key(const SyntaxTree& tree, TSNode entry, const Scope& scope) const;
  /// A list the domain writes only when it holds something (PROVISIONAL), created on its first item.
  static void append(Json& out, const char* key, Json item);

  const Names& names_;
  KindReader kinds_;
  CheckReader checks_;
  std::map<std::string, Item> items_;
  std::map<std::string, std::vector<std::pair<std::string, std::string>>> orders_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DOMAINREADER_HPP
