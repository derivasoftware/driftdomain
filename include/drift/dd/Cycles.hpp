#ifndef DRIFTDOMAIN_DD_CYCLES_HPP
#define DRIFTDOMAIN_DD_CYCLES_HPP

#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Value.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// Each cycle of a ref over a kind and its descendants, found as driftspec's StructureCheck walks: each instance its
/// own node, as ds keys its walk by id, so two of one name are two (DS-1055); depth first from every source in name
/// order, two of one name by their qualified names and then as loaded, edges in the order written; a self edge and an unresolved target are no edge; each
/// set of members once, its path from where the walk entered it, closed (A, B, A). A cycle's value is its names,
/// `entity` the first, `place` where the ref that closes it is written (the instance's ref_locations, DS-1048).
class Cycles {
 public:
  explicit Cycles(const Workspace& workspace) : workspace_(workspace) {}

  std::vector<Value> of(const Json& cycles);

 private:
  void edges(int kind, const std::string& ref);
  void walk(int node);
  void found(int to);
  /// A node's place in the walk's order: its name, its qualified name, its index.
  using Order = std::tuple<std::string, std::string, int>;
  Order order(int instance) const;

  const Workspace& workspace_;
  std::map<Order, std::vector<int>> next_;  ///< each source's targets, walked in its order, as driftspec's std::map by id
  std::map<std::pair<int, int>, Json> placeOf_;  ///< an edge, by its source and its target: where written
  std::vector<Value> out_;
  std::set<std::vector<int>> reported_;  ///< each cycle's members, sorted: one finding per set
  std::set<int> done_;
  std::set<int> onPath_;
  std::vector<int> path_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CYCLES_HPP
