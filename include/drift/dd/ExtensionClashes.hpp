#ifndef DRIFTDOMAIN_DD_EXTENSIONCLASHES_HPP
#define DRIFTDOMAIN_DD_EXTENSIONCLASHES_HPP

#include <string>
#include <vector>

#include "drift/dd/AddedAttribute.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// DS-1004: a layer's `extend` adds to an entity it does not own and never changes it. An attribute the entity
/// already has, its own, a parent's or a trait's, is a clash, reported at the extend's attribute and naming where the
/// entity has it; a descendant that declares it, and another extension of the entity, an ancestor or a descendant
/// that adds it, clash the same way. An entity a domain read does not declare is refused at the extend. Every one is
/// said at once. An entity of a domain not read is not looked at (DS-947).
class ExtensionClashes {
 public:
  /// Every clash of `trees`' extensions against `document`, the domains read, each at its place, in the order read;
  /// the document's reader refuses them with its other refusals, at once.
  static std::vector<std::string> found(const std::vector<SyntaxTree>& trees, const Json& document);

 private:
  explicit ExtensionClashes(const Json& document) : document_(document) {}
  void extension(const SyntaxTree& tree, TSNode node);
  // where `entity` (domain:name) has `attribute`: "<kind> <qualified>" of the declarer, or empty
  std::string declarer(const std::string& domain, const std::string& entity, const std::string& attribute, int depth) const;
  // an entity of `domain` that declares `attribute` itself and derives from `entity`, as "entity <qualified>", or empty
  std::string descendant(const std::string& domain, const std::string& entity, const std::string& attribute) const;
  bool derives(const std::string& domain, const std::string& entity, const std::string& from, int depth) const;
  bool read(const std::string& domain) const;
  const Json* find(const std::string& domain, const char* key, const std::string& name) const;

  const Json& document_;
  std::vector<std::string> errors_;
  std::vector<AddedAttribute> added_;  // the extensions' attributes met so far
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_EXTENSIONCLASHES_HPP
