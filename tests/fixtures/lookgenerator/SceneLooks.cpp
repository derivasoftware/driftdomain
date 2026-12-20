// Generated (python -m driftdomain.ir.lookgenerator) from domains/shapes. Do not edit: tools/regenerate.py --write makes it again.
#include "shapes/SceneLooks.hpp"

namespace drift {
namespace shapes {

// how the domain's instances are drawn by default, its drawn blocks (DS-1353): sources of the tool's layer
std::vector<drift::core::scene::StyleSource> SceneLooks::domain() {
  using drift::core::scene::StyleLayer;
  return {
      {StyleLayer::Tool, "domains/shapes/shapes.dd", 6, "kind shape|square|circle: accent hue-1, chip SHP\n"},
      {StyleLayer::Tool, "domains/shapes/shapes.dd", 14, "kind square: letter P, dash 5 4\n"},
      {StyleLayer::Tool, "domains/shapes/shapes.dd", 21, "kind square: letter S, accent #c0392b, italic yes\n"},
  };
}

}  // namespace shapes
}  // namespace drift
