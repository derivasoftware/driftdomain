#ifndef DRIFTDOMAIN_DD_GROUPS_HPP
#define DRIFTDOMAIN_DD_GROUPS_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Value.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// Each group of a kind's instances by a key (an expression over the member variable): groups in the order their
/// first member comes, members in instance order; a member whose key reads an absent is in no group. A group's
/// value is its members' names, `seq` their ids, `entity` the first.
class Groups {
 public:
  Groups(const Workspace& workspace, std::set<std::string>& inProgress) : workspace_(workspace), inProgress_(inProgress) {}

  std::vector<Value> of(const Json& groups) const;

 private:
  /// The member's key; false when it reads an absent.
  bool keyOf(const Json& by, const std::string& member, int instance, std::string& key) const;

  const Workspace& workspace_;
  std::set<std::string>& inProgress_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_GROUPS_HPP
