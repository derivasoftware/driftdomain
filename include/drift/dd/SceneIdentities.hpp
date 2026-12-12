#ifndef DRIFTDOMAIN_DD_SCENEIDENTITIES_HPP
#define DRIFTDOMAIN_DD_SCENEIDENTITIES_HPP

#include <string>

#include "drift/core/scene/IIdentities.hpp"

namespace drift {
namespace dd {

/// How dd spells a behaviour's identity for the core's scene (DS-1076): a domain draws no behaviour, so no identity
/// it names is one.
class SceneIdentities : public drift::core::scene::IIdentities {
 public:
  std::string subject(const std::string& identity) const override;
  std::string scenario(const std::string& identity) const override;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEIDENTITIES_HPP
