#ifndef DRIFTDOMAIN_DD_SCENEBUILDER_HPP
#define DRIFTDOMAIN_DD_SCENEBUILDER_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/core/scene/SceneDocument.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reported.hpp"

namespace drift {
namespace dd {

/// A domain as the core's scene document (DS-1076, the delta roadmap's step 12), for the core's viewer to show: its
/// kinds, traits and enums as boxes in their modules (ScenePlacer), its bases, traits and refs as links, its rules and diagnostics as
/// the logic layer (RuleViews), and, given instances, each kind's instances counted on its card and what was
/// found on them as breaches.
class SceneBuilder {
 public:
  /// The domains of an IR document and an instance document, which may be empty.
  SceneBuilder(const Json& ir, const Json& instances);
  /// The scene, with `found` in the instances as breaches of its diagnostics; `run`: whether they were run, as none
  /// found says nothing alone (DS-1379).
  drift::core::scene::SceneDocument build(const std::vector<Reported>& found, bool run = false) const;

 private:
  /// A declaration's links: its base and its traits on its unit, its refs from their rows.
  void links(const std::string& domain, const Json& declared, const std::set<std::string>& drawn,
             std::vector<drift::core::scene::Link>& out) const;
  /// The links of each row a concept inherits: those its row has where it is declared, from the concept's own (DS-1377).
  static void inherited(drift::core::scene::SceneDocument& out_doc);
  const Json& ir_;
  const Json& instances_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEBUILDER_HPP
