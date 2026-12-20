#ifndef DRIFTDOMAIN_DD_SCENEPART_HPP
#define DRIFTDOMAIN_DD_SCENEPART_HPP

#include <vector>

#include "drift/core/scene/Member.hpp"
#include "drift/core/scene/Tag.hpp"

namespace drift {
namespace dd {

/// A row's parts and its tags, from which driftcore composes its label with dd's notation (DS-1335).
struct ScenePart {
  drift::core::scene::Member member;
  std::vector<drift::core::scene::Tag> tags;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEPART_HPP
