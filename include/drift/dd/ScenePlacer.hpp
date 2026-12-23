#ifndef DRIFTDOMAIN_DD_SCENEPLACER_HPP
#define DRIFTDOMAIN_DD_SCENEPLACER_HPP

#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "drift/core/layout/Frame.hpp"
#include "drift/core/scene/PlacementProfile.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/core/scene/Vocabulary.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Lineage.hpp"
#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/SceneRow.hpp"
#include "drift/dd/SceneWords.hpp"

namespace drift {
namespace dd {

/// The boxes of a domain's scene, measured (DS-1076): a domain a package, its modules nested in it as they nest by
/// name, each kind, trait and enum a unit in its module with its attributes, refs and values as rows. Each node carries
/// its measures and the document dd's placement profile, every node's children in dd's reading order, and the core
/// places every box from them with its packing engine, as it places ds's scene (DS-1347); dd gives no box (DS-1348).
class ScenePlacer {
 public:
  /// The node a domain's kind, trait or enum is: its domain, a colon, its name.
  static std::string id(const std::string& domain, const std::string& name);
  /// The node of a unit's member row: the unit's, a hash, the row's kind (attr, ref or value; a row a layer brings
  /// adds @ and its layer), a colon, its name, so that no two rows of a unit share an identity (DS-1347).
  static std::string row(const std::string& unit, const std::string& kind, const std::string& member);
  /// How dd measures and arranges its scene, for the core to place it (DS-1347): ds's measures, no inheritance tree,
  /// no ports, units in the order dd gives them and room above a nested module for its name.
  static drift::core::scene::PlacementProfile profile();

  /// The domains of an IR document, each unit labelled as its domain's SceneFacts over `instances` gives it.
  ScenePlacer(const Json& ir, const Json& instances);
  /// The nodes in drawing order, each with its measures, and dd's profile: the core places them, dd gives no box
  /// (DS-1348).
  drift::core::scene::SceneDocument place() const;
  /// dd's frames, each sized as dd measures it, the top one holding the domains: what the layout's packing engine places
  /// where the core places the scene, which the tests hold the core to.
  const drift::core::layout::Frame& frames() const;

 private:
  // the measures of ds's scene, so that a domain reads as a design does
  static constexpr double kRow = 11;
  static constexpr double kHead = 22;
  static constexpr double kUnitPadBottom = 6;
  /// a character of a head and of a row as the viewer writes them at zoom 1, measured: its mono font advances 0.602 of
  /// its size, a head's font is 12 and a row's 0.78 of the row's 11. driftcore declares no viewer metric yet
  /// (DS-1333's friction 3, not in DS-1334), so dd keeps its own
  static constexpr double kHeadCharWidth = 7.23;
  static constexpr double kRowCharWidth = 5.17;
  /// beside a head's name, the kind's badge before it and the marker after it; beside a row, its inset and bullet
  /// before it and a margin after it
  static constexpr double kHeadRoom = 40;
  static constexpr double kRowRoom = 20;
  /// the unit a row is inherited from, in a font 0.8 of the row's, and the gap before it; a group's dot in a head
  static constexpr double kFromScale = 0.8;
  static constexpr double kFromRoom = 6;
  static constexpr double kGroupDot = 11;
  /// the bases the viewer writes after a head, in a font 0.85 of the head's
  static constexpr double kFarScale = 0.85;
  /// a head grows for its bases up to this, past which the viewer cuts them
  static constexpr double kFarMaxW = 260;
  /// a unit is no narrower, so that the viewer writes its name at the zoom that shows the whole domain
  static constexpr double kUnitMinW = 200;
  static constexpr double kUnitMaxW = 560;
  /// a unit is no shorter, so that the viewer writes its name at the zoom that shows the whole domain
  static constexpr double kUnitMinH = 50;
  /// the room above a module for its name, which the viewer writes above it when its head is too short on screen
  static constexpr double kLabelRoom = 56;

  /// What the layers of an IR document bring to the units of the domains they use: rows by unit (DS-1345).
  void layers(const Json& ir);
  /// A domain's package, with its modules.
  drift::core::layout::Frame package(const Json& domain);
  /// The module `path` of a domain and every module under it.
  drift::core::layout::Frame module(const std::string& domain, const std::string& path, const std::string& parent);
  /// What a unit declares and what the layers add to it, as rows: its attributes, its refs, its values.
  std::vector<SceneRow> rows(const std::string& uid, const Json& declared) const;
  /// A concept's rows (DS-1377): its own, then those of each base and trait it has them from, the nearest first, but
  /// one of a name it has already.
  std::vector<SceneRow> whole(const std::string& uid, const Json& declared) const;
  /// As wide as the viewer writes, closing a row, the unit it is inherited from; 0 for the unit's own.
  double fromWidth(const std::string& from) const;
  /// A unit and its rows, each row with its kind of identity (attr, ref, value, with @layer when a layer brings it).
  drift::core::layout::Frame unit(const std::string& domain, const Json& declared, const std::string& stereotype,
                                  const std::string& parent);
  /// What the viewer writes after a unit's name: " ◁ " and its bases in another module, each as its own head reads.
  std::string far(const std::string& domain, const Json& declared) const;
  /// A frame drawn as nothing that holds a module with room above it for its name.
  static drift::core::layout::Frame room(drift::core::layout::Frame module);
  /// A frame of a box that holds others, arranged in shelves.
  static drift::core::layout::Frame shelves(const std::string& id, double pad, double head, double gap);
  void node(const std::string& id, const std::string& kind, const std::string& parent, const std::string& label,
            const std::string& stereotype);
  /// As wide as the viewer writes `text` in a head at zoom 1, after the kind's badge and before the marker.
  static double headWidth(const std::string& text);
  /// As wide as the viewer writes `text` in a row at zoom 1, after its bullet.
  static double rowWidth(const std::string& text);

  drift::core::scene::Vocabulary words_;  ///< the words dd declares to driftcore, which composes a row's label (DS-1335)
  std::map<std::string, SceneFacts> facts_;  ///< per domain
  drift::core::layout::Frame root_;
  std::map<std::string, drift::core::scene::Node> nodes_;
  /// per unit, as domain:entity: the attributes a layer's extension adds, each its layer, its member's name and its
  /// row, marked with its layer
  std::map<std::string, std::vector<std::tuple<std::string, std::string, ScenePart>>> added_;
  /// per unit, as domain:entity: the relations a layer starts there, as added_
  std::map<std::string, std::vector<std::tuple<std::string, std::string, ScenePart>>> related_;
  /// per domain, each module's path -> its units, as declared: entity, trait or enum
  std::map<std::string, std::map<std::string, std::vector<std::pair<const Json*, std::string>>>> units_;
  Lineage lineage_;                              ///< what each unit descends from (DS-1377)
  std::map<std::string, const Json*> declared_;  ///< each entity and trait, by its unit
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEPLACER_HPP
