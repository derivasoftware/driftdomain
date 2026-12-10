#ifndef DRIFTDOMAIN_DD_STORE_GROUP_HPP
#define DRIFTDOMAIN_DD_STORE_GROUP_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace drift {
namespace dd {
namespace store {

/// What a group or a cycle binding binds: the instance a finding is reported at (the group's first member, the
/// cycle's start), the members in order (a cycle has none: it is a path of names), and their names (a cycle's path,
/// its start written again at the end), as the engine's Groups and Cycles give them; a cycle's place, where the ref that
/// closes it is written, when written (DS-1048).
struct Group {
  int at = -1;
  std::vector<int> ids;
  std::vector<std::string> names;
  std::string file;     ///< a cycle: where the ref that closes it is written (DS-1048)
  std::int64_t line = 0;
  bool placed = false;  ///< whether it is written there
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_GROUP_HPP
