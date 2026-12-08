#ifndef DRIFTDOMAIN_DD_KINDMERGER_HPP
#define DRIFTDOMAIN_DD_KINDMERGER_HPP

#include <string>
#include <vector>

#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/DeclReader.hpp"
#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// An entity's declarations gathered once every kind is registered: its parent's first, then each trait's (its
/// attributes, its refs once whichever kinds use it, its transitions and rules), then its own. An attribute declared
/// again replaces the one it has; a rule is had once.
class KindMerger {
 public:
  explicit KindMerger(Model& model) : model_(model), decls_(model) {}

  /// Merges `kind`, its parent first; a kind already merged is left as it is.
  void merge(int kind);

 private:
  void inherit(int kind);
  void traits(int kind, const std::string& where);
  void attributes(int kind, const std::string& where, std::vector<int>& rules);
  void refs(int kind, const std::string& where, std::vector<int>& rules);
  void putAttribute(int kind, const AttributeDecl& attribute);
  void putRule(int kind, int rule);

  Model& model_;
  DeclReader decls_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_KINDMERGER_HPP
