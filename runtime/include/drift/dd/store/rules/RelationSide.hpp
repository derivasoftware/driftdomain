#ifndef DRIFTDOMAIN_DD_STORE_RULES_RELATIONSIDE_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RELATIONSIDE_HPP

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// One way of a relation's pairs, by index (DS-1134): each key's values in the order written, the keys in order of
/// their places. TableFacts reads a relation forward and backward through two of them.
struct RelationSide {
  using Span = std::pair<const int*, const int*>;
  std::vector<int> keys;
  std::vector<std::size_t> starts;  ///< where each key's values begin; one more, the end
  std::vector<int> values;

  /// the values of key, in the order written; empty when key has none
  Span of(int key) const {
    const auto k = std::lower_bound(keys.begin(), keys.end(), key);
    if (key < 0 || k == keys.end() || *k != key) return {nullptr, nullptr};
    const std::size_t at = static_cast<std::size_t>(k - keys.begin());
    return {values.data() + starts[at], values.data() + starts[at + 1]};
  }
  /// the pairs, each (key, value), grouped by key, each key's in the order given
  void fill(std::vector<std::pair<int, int>> pairs) {
    std::stable_sort(pairs.begin(), pairs.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    values.reserve(pairs.size());
    for (const auto& [key, value] : pairs) {
      if (keys.empty() || keys.back() != key) {
        keys.push_back(key);
        starts.push_back(values.size());
      }
      values.push_back(value);
    }
    starts.push_back(values.size());
  }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif
