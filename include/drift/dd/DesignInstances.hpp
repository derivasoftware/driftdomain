#ifndef DRIFTDOMAIN_DD_DESIGNINSTANCES_HPP
#define DRIFTDOMAIN_DD_DESIGNINSTANCES_HPP

#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// Domains as instances of a domain that describes the .dd language (domains/driftdomain): the document its generated face
/// loads. What is written is what that domain describes and no table here: each construct of the grammar is an instance of
/// the kind named as it, each field of it the member of the same name, and each construct it holds a target of a contains
/// ref. The core's bases are instances too: an entity may name one. What the domain has no place for is refused where it is written, never left out.
class DesignInstances {
 public:
  /// `language` is the document dd read gives of the domain that describes the language.
  DesignInstances(const std::vector<SyntaxTree>& trees, const Json& language);

  /// The document of instances; ReadError at the first construct or field the language's domain does not describe.
  Json document();

 private:
  // an instance is known by its place in the document: `at`
  std::size_t instance(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::string& container);
  void members(const SyntaxTree& tree, TSNode node, const Scope& scope, std::size_t at, const Json& kind);
  void field(const SyntaxTree& tree, TSNode value, const std::string& name, const Scope& scope, std::size_t at, const Json& kind);
  /// A child with no field: a construct a contains ref takes, or a clause that begins with its member's word.
  void held(const SyntaxTree& tree, TSNode child, const Scope& scope, std::size_t at, const Json& kind);
  void link(const SyntaxTree& tree, TSNode value, const Json& ref, const Scope& scope, std::size_t at);
  void value(std::size_t at, const Json& attribute, const std::string& text);
  /// The kinds the expressions under `node` range over, on the nearest construct whose kind says them.
  void ranges(const SyntaxTree& tree, TSNode node, const Scope& scope);

  std::string identity(const std::string& construct, const std::string& name, const Scope& scope, const std::string& container);
  /// The instance a name written stands for, as the reader of the domain finds it.
  std::string named(const std::string& written, const Json& ref, const Scope& scope) const;
  const Json* kindOf(const std::string& construct) const;
  /// The attribute that names an instance of the kind: the first that is a name and is always written.
  static std::string naming(const Json& kind);
  static const Json* member(const Json& kind, const char* group, const std::string& name);
  static bool takes(const Json& ref, const std::string& construct);
  static std::vector<std::string> targets(const Json& ref);
  /// The name without its modules or its domain.
  static std::string bare(const std::string& name);
  /// A construct's name as its kind has it, '-' for '_'.
  static std::string kindName(std::string construct);
  static std::string written(const SyntaxTree& tree, TSNode value);
  bool many(const Json& attribute) const;
  [[noreturn]] void refuse(const SyntaxTree& tree, TSNode node, const std::string& what) const;

  const std::vector<SyntaxTree>& trees_;
  Names names_;
  std::string domain_;                              // the language's domain
  std::unordered_map<std::string, Json> kinds_;     // by the construct's name, '-' for '_'
  std::map<std::string, std::string> types_;        // the language's field type families, to their base
  std::vector<std::string> bases_;                  // the core's
  std::set<std::string> outside_;                   // what stands in no domain: the core's bases, the traits at a file's top
  std::vector<Json> instances_;
  std::unordered_map<std::string, std::size_t> open_;        // a domain or a module, reopened: one instance
  std::unordered_map<std::string, int> repeated_;
  std::vector<std::pair<std::size_t, const Json*>> around_;  // the constructs being read, outermost first
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DESIGNINSTANCES_HPP
