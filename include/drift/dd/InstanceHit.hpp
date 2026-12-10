#ifndef DRIFTDOMAIN_DD_INSTANCEHIT_HPP
#define DRIFTDOMAIN_DD_INSTANCEHIT_HPP

#include <string>

namespace drift {
namespace dd {

/// An instance a breaking change of the domain is predicted to break (DS-1045): the instance, by qualified name; what
/// breaks it (kind removed, made abstract, name pattern, attribute removed, value refused, attribute required, ref
/// removed, ref bounds, ref target, ref required) with the member it is about; and the key of the domain's change it
/// comes from, empty when none of the delta's changes is found for it.
struct InstanceHit {
  std::string instance;
  std::string why;
  std::string key;
};

}  // namespace dd
}  // namespace drift

#endif
