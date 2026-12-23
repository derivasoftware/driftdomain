#ifndef DRIFTDOMAIN_DD_SCENEROW_HPP
#define DRIFTDOMAIN_DD_SCENEROW_HPP

#include <string>

#include "drift/dd/ScenePart.hpp"

namespace drift {
namespace dd {

/// A row of a unit before it is measured (DS-1377): the kind and name that make its identity in the unit, and the unit
/// it is inherited from, empty when it is the unit's own.
struct SceneRow {
  std::string kind;        ///< attr, ref or value; with @layer when a layer brings it
  std::string key;         ///< the member's name; a row of values, its first
  std::string name;        ///< what it is named by when only names are drawn
  std::string stereotype;  ///< attribute, ref or value
  ScenePart part;
  std::string from;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEROW_HPP
