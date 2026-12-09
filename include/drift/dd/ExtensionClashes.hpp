#ifndef DRIFTDOMAIN_DD_EXTENSIONCLASHES_HPP
#define DRIFTDOMAIN_DD_EXTENSIONCLASHES_HPP

#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// DS-1004: a layer's `extend` adds to an entity it does not own and never changes it. An attribute the entity
/// already has, its own, a parent's or a trait's, is a clash, reported at the extend's attribute and naming where the
/// entity has it; every clash at once. An entity of a domain not read is not looked at (DS-947).
class ExtensionClashes {
 public:
  /// ReadError naming every clash of `trees`' extensions against `document`, the domains read.
  static void check(const std::vector<SyntaxTree>& trees, const Json& document);

 private:
  explicit ExtensionClashes(const Json& document) : document_(document) {}
  void extension(const SyntaxTree& tree, TSNode node);
  // where `entity` (domain:name) has `attribute`: "<kind> <qualified>" of the declarer, or empty
  std::string declarer(const std::string& domain, const std::string& entity, const std::string& attribute, int depth) const;
  const Json* find(const std::string& domain, const char* key, const std::string& name) const;

  const Json& document_;
  std::vector<std::string> errors_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_EXTENSIONCLASHES_HPP
