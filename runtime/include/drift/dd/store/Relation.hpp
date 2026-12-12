#ifndef DRIFTDOMAIN_DD_STORE_RELATION_HPP
#define DRIFTDOMAIN_DD_STORE_RELATION_HPP

#include <algorithm>
#include <initializer_list>
#include <unordered_map>
#include <utility>
#include <vector>

namespace drift {
namespace dd {
namespace store {

/// A ref's pairs (from, to), indexed both ways. Once loaded and settled, each instance's targets and sources are sorted
/// and each once, as the engine's Workspace::navigate gives them, and read in place.
struct Relation {
  std::vector<std::pair<int, int>> rows;
  std::unordered_map<int, std::vector<int>> forward;
  std::unordered_map<int, std::vector<int>> backward;
  /// Each instance's targets in the order they were loaded, each once at its first place, made by settle(): the order
  /// ds's Resolver climbs a type's bases in, for member() (Workspace::written, DS-958).
  std::unordered_map<int, std::vector<int>> ordered;
  /// Room for `n` instances on each side, so loading rehashes neither index.
  void reserve(std::size_t n) {
    rows.reserve(n);
    forward.reserve(n);
    backward.reserve(n);
    ordered.reserve(n);
  }
  void add(int from, int to) {
    rows.emplace_back(from, to);
    forward[from].push_back(to);
    backward[to].push_back(from);
  }
  /// Each instance's targets and sources sorted, each once, and its targets in load order, each once: called when
  /// every name is resolved.
  void settle() {
    for (auto* index : {&forward, &backward})
      for (auto& entry : *index) {
        std::sort(entry.second.begin(), entry.second.end());
        entry.second.erase(std::unique(entry.second.begin(), entry.second.end()), entry.second.end());
      }
    ordered.clear();
    for (const auto& row : rows) {
      std::vector<int>& to = ordered[row.first];
      if (std::find(to.begin(), to.end(), row.second) == to.end()) to.push_back(row.second);
    }
  }
  const std::vector<int>& targets(int from) const { return of(forward, from); }
  /// from's targets in the order they were loaded, each once at its first place, once settled (ordered, DS-958).
  const std::vector<int>& inOrder(int from) const { return of(ordered, from); }
  const std::vector<int>& sources(int to) const { return of(backward, to); }

  /// The union of several relations' targets of `from` (or sources of `to`), sorted, each once: a trait's ref is one
  /// relation per kind that has it, and its inverse reads them all.
  static std::vector<int> targets_of(std::initializer_list<const Relation*> relations, int from) {
    return merged(relations, from, false);
  }
  static std::vector<int> sources_of(std::initializer_list<const Relation*> relations, int to) {
    return merged(relations, to, true);
  }

 private:
  static std::vector<int> merged(std::initializer_list<const Relation*> relations, int id, bool backward) {
    std::vector<int> out;
    for (const Relation* r : relations) {
      const std::vector<int>& part = backward ? r->sources(id) : r->targets(id);
      out.insert(out.end(), part.begin(), part.end());
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
  }
  static const std::vector<int>& of(const std::unordered_map<int, std::vector<int>>& index, int id) {
    static const std::vector<int> kNone;
    auto it = index.find(id);
    return it == index.end() ? kNone : it->second;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RELATION_HPP
