#ifndef DRIFTDOMAIN_DD_STORE_RELATION_HPP
#define DRIFTDOMAIN_DD_STORE_RELATION_HPP

#include <unordered_map>
#include <utility>
#include <vector>

namespace drift {
namespace dd {
namespace store {

/// A ref's pairs (from, to), indexed both ways.
struct Relation {
  std::vector<std::pair<int, int>> rows;
  std::unordered_map<int, std::vector<int>> forward;
  std::unordered_map<int, std::vector<int>> backward;
  void add(int from, int to) {
    rows.emplace_back(from, to);
    forward[from].push_back(to);
    backward[to].push_back(from);
  }
  std::vector<int> targets(int from) const {
    auto it = forward.find(from);
    return it == forward.end() ? std::vector<int>{} : it->second;
  }
  std::vector<int> sources(int to) const {
    auto it = backward.find(to);
    return it == backward.end() ? std::vector<int>{} : it->second;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RELATION_HPP
