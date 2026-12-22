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
  /// No pair, as before anything was loaded.
  void clear() {
    rows.clear();
    forward.clear();
    backward.clear();
    ordered.clear();
  }
  /// One pair more, or one less, in a settled relation, its indexes left settled (DS-1363). `rows` is not kept: what
  /// reads it runs after every name is resolved again.
  void relate(int from, int to) {
    if (!placed(forward[from], to)) return;
    placed(backward[to], from);
    ordered[from].push_back(to);
  }
  void unrelate(int from, int to) {
    taken(forward, from, to);
    taken(backward, to, from);
    taken(ordered, from, to);
  }
  bool holds(int from, int to) const {
    const std::vector<int>& to_ = targets(from);
    return std::binary_search(to_.begin(), to_.end(), to);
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
  // `id` put in its place in a sorted list; false when it was there
  static bool placed(std::vector<int>& ids, int id) {
    const auto at = std::lower_bound(ids.begin(), ids.end(), id);
    if (at != ids.end() && *at == id) return false;
    ids.insert(at, id);
    return true;
  }
  static void taken(std::unordered_map<int, std::vector<int>>& index, int key, int id) {
    const auto held = index.find(key);
    if (held == index.end()) return;
    const auto at = std::find(held->second.begin(), held->second.end(), id);
    if (at != held->second.end()) held->second.erase(at);
    if (held->second.empty()) index.erase(held);
  }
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
