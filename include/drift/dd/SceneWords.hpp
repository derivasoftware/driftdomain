#ifndef DRIFTDOMAIN_DD_SCENEWORDS_HPP
#define DRIFTDOMAIN_DD_SCENEWORDS_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/core/scene/SceneDocument.hpp"
#include "drift/core/scene/SceneKind.hpp"
#include "drift/core/scene/SceneTag.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// The words dd writes in its scene, declared to driftcore (DS-1335): a domain and a module containers, an entity a
/// type, a trait a contract, an enum a value, and its rows members with dd's notation (name: type? = default,
/// name -> target [bounds] : base, an enum's values as written); the tags written in a row's label, «syntax»,
/// «derived», «layer NAME» and any other source an attribute says, and perspective, a kind's, concept, an entity's mark,
/// and the domains' semantic groups (DS-1376), for the styles alone.
class SceneWords {
 public:
  static std::vector<drift::core::scene::SceneKind> kinds();
  /// The tags dd itself writes, whose names no group of a domain takes (DS-1376).
  static const std::set<std::string>& reserved();
  /// The tags, every source the IR document's attributes say among them.
  static std::vector<drift::core::scene::SceneTag> tags(const Json& ir);
  /// How dd's page is made (REQ-01827-1): a domain has boxes, diagnostics and rules, so those are its panels, a card's
  /// tabs and a module's counts; `run`: whether what the domain finds in its data was given.
  static drift::core::scene::SceneView view(bool run);
  /// The look of a domain's own box, which no entity of the metadomain is.
  static drift::core::scene::StyleSource style();
  /// A document that holds only the words, for driftcore's Vocabulary.
  static drift::core::scene::SceneDocument declared(const Json& ir);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEWORDS_HPP
