#ifndef DRIFTDOMAIN_DD_STORE_CYCLES_HPP
#define DRIFTDOMAIN_DD_STORE_CYCLES_HPP

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "drift/dd/store/Group.hpp"
#include "drift/dd/store/Relation.hpp"
#include "drift/dd/store/StoreBase.hpp"

namespace drift {
namespace dd {
namespace store {

/// The cycles a ref makes among some instances, each once, as the engine's Cycles finds them: each instance is its
/// own node, as ds keys its walk by id, so two of one name are two (DS-1055); the nodes are walked in their names'
/// order, two of one name by their qualified names and then as loaded; an edge is a written name the ref resolved to
/// another instance.
class Cycles {
 public:
  explicit Cycles(const StoreBase& store) : store_(store) {}

  std::vector<Group> of(const std::vector<int>& candidates, const Relation& relation, const std::string& ref) {
    edges(candidates, relation, ref);
    for (const auto& entry : next_)
      if (!done_.count(std::get<2>(entry.first))) walk(std::get<2>(entry.first));
    return out_;
  }

 private:
  void edges(const std::vector<int>& candidates, const Relation& relation, const std::string& ref) {
    for (int i : candidates)
      for (const std::string& written : store_.wrote(i, ref))
        for (int t : relation.targets(i)) {
          const Instance& target = store_.at(t);
          if (t == i || (target.name != written && target.qname() != written)) continue;
          next_[order(i)].push_back(t);
          placeOf_.emplace(std::make_pair(i, t), where(i, ref, written));
        }
  }

  // where the instance's ref writes the target, or none (DS-1048)
  const std::pair<std::string, std::int64_t>* where(int id, const std::string& ref, const std::string& target) const {
    const auto by = store_.at(id).wroteAt.find(ref);
    if (by == store_.at(id).wroteAt.end()) return nullptr;
    const auto at = by->second.find(target);
    return at == by->second.end() ? nullptr : &at->second;
  }

  // a node's place in the walk's order: its name, its qualified name, its index
  using Order = std::tuple<std::string, std::string, int>;
  Order order(int id) const { return {store_.at(id).name, store_.at(id).qname(), id}; }

  void walk(int node) {
    path_.push_back(node);
    onPath_.insert(node);
    const auto out = next_.find(order(node));
    const std::vector<int> targets = out == next_.end() ? std::vector<int>{} : out->second;
    for (int t : targets) {
      if (onPath_.count(t))
        found(t);
      else if (!done_.count(t))
        walk(t);
    }
    onPath_.erase(node);
    path_.pop_back();
    done_.insert(node);
  }

  void found(int to) {
    const std::vector<int> cycle(std::find(path_.begin(), path_.end(), to), path_.end());
    std::vector<int> key = cycle;
    std::sort(key.begin(), key.end());
    if (!reported_.insert(key).second) return;
    Group g;
    for (int i : cycle) g.names.push_back(store_.at(i).name);
    g.names.push_back(store_.at(to).name);
    g.at = cycle.front();
    const auto closing = placeOf_.find(std::make_pair(path_.back(), to));  // the edge that closes it (DS-1048)
    if (closing != placeOf_.end() && closing->second) {
      g.file = closing->second->first;
      g.line = closing->second->second;
      g.placed = true;
    }
    out_.push_back(g);
  }

  const StoreBase& store_;
  std::map<Order, std::vector<int>> next_;  ///< each source's targets, walked in its order
  std::map<std::pair<int, int>, const std::pair<std::string, std::int64_t>*> placeOf_;  ///< an edge: where written
  std::vector<Group> out_;
  std::set<std::vector<int>> reported_;  ///< each cycle's members, sorted: one group per set
  std::set<int> done_;
  std::set<int> onPath_;
  std::vector<int> path_;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_CYCLES_HPP
