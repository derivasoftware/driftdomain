#ifndef DRIFTDOMAIN_DD_CYCLES_HPP
#define DRIFTDOMAIN_DD_CYCLES_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Value.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// Each cycle of a ref over a kind and its descendants, found as driftspec's StructureCheck walks: depth first from
/// every source in name order, edges in the order written; a self edge and an unresolved target are no edge; each
/// set of members once, its path from where the walk entered it, closed (A, B, A). A cycle's value is its names,
/// `entity` the first, `place` where the ref that closes it is written (the instance's ref_locations, DS-1048).
class Cycles {
 public:
  explicit Cycles(const Workspace& workspace) : workspace_(workspace) {}

  std::vector<Value> of(const Json& cycles);

 private:
  void edges(int kind, const std::string& ref);
  void walk(const std::string& node);
  void found(const std::string& to);

  const Workspace& workspace_;
  std::map<std::string, std::vector<int>> next_;  ///< by name, as driftspec's std::map by id
  std::map<std::string, int> idOf_;
  std::map<std::pair<std::string, int>, Json> placeOf_;  ///< an edge, by its source's name and its target: where written
  std::vector<Value> out_;
  std::set<std::string> reported_;
  std::set<std::string> done_;
  std::set<std::string> onPath_;
  std::vector<std::string> path_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CYCLES_HPP
