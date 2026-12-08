#ifndef DRIFTDOMAIN_DD_STORE_CYCLES_HPP
#define DRIFTDOMAIN_DD_STORE_CYCLES_HPP

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/Group.hpp"
#include "drift/dd/store/Relation.hpp"
#include "drift/dd/store/StoreBase.hpp"

namespace drift {
namespace dd {
namespace store {

/// The cycles a ref makes among some instances, each once, as the engine's Cycles finds them: the instances are
/// nodes by their names, walked in the names' order, and an edge is a written name the ref resolved to another
/// instance.
class Cycles {
 public:
  explicit Cycles(const StoreBase& store) : store_(store) {}

  std::vector<Group> of(const std::vector<int>& candidates, const Relation& relation, const std::string& ref) {
    edges(candidates, relation, ref);
    for (const auto& entry : next_)
      if (!done_.count(entry.first)) walk(entry.first);
    return out_;
  }

 private:
  void edges(const std::vector<int>& candidates, const Relation& relation, const std::string& ref) {
    for (int i : candidates)
      for (const std::string& written : store_.wrote(i, ref))
        for (int t : relation.targets(i)) {
          const Instance& target = store_.at(t);
          if (t == i || (target.name != written && target.qname() != written)) continue;
          next_[store_.at(i).name].push_back(t);
          idOf_[store_.at(i).name] = i;
          idOf_[target.name] = t;
        }
  }

  void walk(const std::string& node) {
    path_.push_back(node);
    onPath_.insert(node);
    const std::vector<int> targets = next_[node];
    for (int t : targets) {
      const std::string& to = store_.at(t).name;
      if (onPath_.count(to))
        found(to);
      else if (!done_.count(to))
        walk(to);
    }
    onPath_.erase(node);
    path_.pop_back();
    done_.insert(node);
  }

  void found(const std::string& to) {
    const std::vector<std::string> cycle(std::find(path_.begin(), path_.end(), to), path_.end());
    std::vector<std::string> key = cycle;
    std::sort(key.begin(), key.end());
    std::string joined;
    for (const std::string& s : key) joined += s + "|";
    if (!reported_.insert(joined).second) return;
    Group g;
    g.names = cycle;
    g.names.push_back(to);
    g.at = idOf_[cycle.front()];
    out_.push_back(g);
  }

  const StoreBase& store_;
  std::map<std::string, std::vector<int>> next_;
  std::map<std::string, int> idOf_;
  std::vector<Group> out_;
  std::set<std::string> reported_;
  std::set<std::string> done_;
  std::set<std::string> onPath_;
  std::vector<std::string> path_;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_CYCLES_HPP
