// Generated (python -m driftdomain.ir.lookgenerator) from domains/driftdomain. Do not edit: tools/regenerate.py --write makes it again.
#include "drift/dd/SceneLooks.hpp"

namespace drift {
namespace dd {

// how the domain's instances are drawn by default, its drawn blocks (DS-1353): sources of the tool's layer
std::vector<drift::core::scene::StyleSource> SceneLooks::domain() {
  using drift::core::scene::StyleLayer;
  return {
      {StyleLayer::Tool, "domains/driftdomain/kinds.dd", 7, "kind trait: letter T, chip TRT, accent hue-2\n"},
      {StyleLayer::Tool, "domains/driftdomain/kinds.dd", 21, "kind entity: letter E, chip ENT, accent hue-1\n"},
      {StyleLayer::Tool, "domains/driftdomain/kinds.dd", 44, "kind enum: letter E, chip ENM, accent hue-4\n"},
  };
}

}  // namespace dd
}  // namespace drift
