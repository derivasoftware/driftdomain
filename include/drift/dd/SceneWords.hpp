#ifndef DRIFTDOMAIN_DD_SCENEWORDS_HPP
#define DRIFTDOMAIN_DD_SCENEWORDS_HPP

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
/// «derived», «layer NAME» and any other source an attribute says, and perspective, a kind's, for the styles alone.
class SceneWords {
 public:
  static std::vector<drift::core::scene::SceneKind> kinds();
  /// dd's layer of rules (DS-1337): the letter, chip and accent of each kind dd declares; a domain, a module and the
  /// rows take the core's look of their role.
  static const std::string& style();
  /// The tags, every source the IR document's attributes say among them.
  static std::vector<drift::core::scene::SceneTag> tags(const Json& ir);
  /// A document that holds only the words, for driftcore's Vocabulary.
  static drift::core::scene::SceneDocument declared(const Json& ir);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEWORDS_HPP
