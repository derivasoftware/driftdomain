#ifndef DRIFTDOMAIN_DD_UNREADDOMAINS_HPP
#define DRIFTDOMAIN_DD_UNREADDOMAINS_HPP

#include <string>
#include <vector>

#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// The domains a run names and did not load (DS-1004, the Owner's rule 3): an instance of a kind of such a domain is
/// an external dependency, never a finding. Each domain is listed once, the first named first, and the engine writes the
/// list in its document (`not_read`), where a misspelt domain shows. As driftcore's UnreadRoots, over dd's own test of a
/// loaded domain: one that declares a kind (a domain an instance names is interned, so being known is not being
/// loaded). dd's paths do not map one to one to domains, so it keeps no driftcore Workspace (w2:p2C, DS-1004).
class UnreadDomains {
 public:
  explicit UnreadDomains(const Model& model) : model_(model) {}

  /// Whether the domain `name` is loaded; one that is not is noted, once. An empty name, what split() gives a name with
  /// no prefix, is dd's own: true, never noted.
  bool refer(const std::string& name);
  /// The domains noted, the first named first, each once.
  const std::vector<std::string>& names() const { return names_; }
  void clear() { names_.clear(); }

 private:
  bool loaded(const std::string& name) const;

  const Model& model_;
  std::vector<std::string> names_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_UNREADDOMAINS_HPP
