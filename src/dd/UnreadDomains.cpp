#include "drift/dd/UnreadDomains.hpp"

#include <algorithm>

namespace drift {
namespace dd {

bool UnreadDomains::refer(const std::string& name) {
  if (name.empty() || loaded(name)) return true;  // no prefix: a name of dd's own, as UnreadRoots takes it
  if (std::find(names_.begin(), names_.end(), name) == names_.end()) names_.push_back(name);
  return false;
}

bool UnreadDomains::loaded(const std::string& name) const {
  const int domain = model_.domainId(name);
  if (domain < 0) return false;
  for (int k = 0; k < model_.kindCount(); ++k)
    if (model_.kind(k).domain == domain) return true;
  return false;
}

}  // namespace dd
}  // namespace drift
