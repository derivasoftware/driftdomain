#ifndef DRIFTDOMAIN_DD_NAMES_HPP
#define DRIFTDOMAIN_DD_NAMES_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/Scope.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// What every file of a set declares, read once before any is read into the IR: each domain's entities, traits and
/// enums by their name through the modules, its refs, every enum value and name, and every attribute and ref name.
class Names {
 public:
  explicit Names(const std::vector<SyntaxTree>& trees);

  /// A name as written to the name the IR uses: searched in the scope's module, then outwards to the domain's root;
  /// `d:path` is another domain's and is kept; a name nothing declares as `kind` is kept (the engine reports it).
  std::string resolve(const std::string& text, const std::string& kind, const Scope& scope) const;
  /// Whether `text` names something declared as `kind`, searched as resolve searches: a name written by its full path
  /// (analysis.enums.kind) resolves to itself and is still declared (DS-1159).
  bool declares(const std::string& text, const std::string& kind, const Scope& scope) const;
  /// Every enum value: the names after an enum's own, its family left out.
  const std::set<std::string>& enumValues() const { return enumValues_; }
  /// Every enum's own name, in any domain or trait.
  const std::set<std::string>& enumNames() const { return enumNames_; }
  /// Every attribute and ref name, and `name`: a bare word an expression reads as a path, not an enum value.
  const std::set<std::string>& paths() const { return paths_; }
  /// The ref names of a domain's entities and traits, over every file it is opened in.
  const std::set<std::string>& refsOf(const std::string& domain) const;

 private:
  /// The declared name `text` stands for as `kind`, or null when nothing declares it so.
  const std::string* lookup(const std::string& text, const std::string& kind, const Scope& scope) const;
  void gather(const SyntaxTree& tree, TSNode node);
  void declare(const SyntaxTree& tree, TSNode node, const std::string& domain, const std::vector<std::string>& modules);

  std::set<std::string> enumValues_;
  std::set<std::string> enumNames_;
  std::set<std::string> paths_{"name"};
  std::map<std::string, std::set<std::string>> refs_;
  std::map<std::string, std::map<std::string, std::string>> declared_;  // domain -> name through its modules -> kind
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_NAMES_HPP
