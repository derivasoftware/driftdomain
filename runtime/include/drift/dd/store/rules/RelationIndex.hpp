#ifndef DRIFTDOMAIN_DD_STORE_RULES_RELATIONINDEX_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RELATIONINDEX_HPP

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/RelationSide.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A relation of TableFacts, by index (DS-1134): its pairs as written, then, settled, both ways, and its sources in
/// the order of their names.
struct RelationIndex {
  std::vector<std::pair<int, int>> written;  ///< (from, to), as written; emptied once settled
  RelationSide forward;
  RelationSide backward;
  std::vector<int> holders;  ///< each source once, in the order of rank

  /// both ways made from what was written; rank gives each index its place among the names
  void settle(const std::vector<int>& rank) {
    std::vector<std::pair<int, int>> back;
    back.reserve(written.size());
    for (const auto& [from, to] : written) back.emplace_back(to, from);
    forward.fill(std::move(written));
    backward.fill(std::move(back));
    written = {};
    holders = forward.keys;
    std::sort(holders.begin(), holders.end(),
              [&rank](int a, int b) { return rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)]; });
  }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif
