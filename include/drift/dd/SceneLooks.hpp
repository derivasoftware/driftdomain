#ifndef DRIFTDOMAIN_DD_SCENELOOKS_HPP
#define DRIFTDOMAIN_DD_SCENELOOKS_HPP

#include <vector>

#include "drift/core/scene/StyleSource.hpp"

namespace drift {
namespace dd {

/// How dd draws its instances by default (DS-1353): the metadomain's drawn blocks as sources of the tool's layer, one
/// per block at its .dd file and line. src/dd/SceneLooks.cpp is generated from domains/driftdomain by the look
/// generator and checked in; tools/regenerate.py --write makes it again.
class SceneLooks {
 public:
  static std::vector<drift::core::scene::StyleSource> domain();
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENELOOKS_HPP
