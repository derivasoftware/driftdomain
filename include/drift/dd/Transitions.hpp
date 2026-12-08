#ifndef DRIFTDOMAIN_DD_TRANSITIONS_HPP
#define DRIFTDOMAIN_DD_TRANSITIONS_HPP

#include <set>
#include <string>
#include <utility>

namespace drift {
namespace dd {

/// The moves an enum-valued attribute may make from one version of an instance to the next.
struct Transitions {
  std::string attribute;
  std::set<std::pair<std::string, std::string>> edges;  ///< (from, to) a value may move along
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_TRANSITIONS_HPP
