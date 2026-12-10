#include "drift/dd/Cycles.hpp"

#include <algorithm>

namespace drift {
namespace dd {

std::vector<Value> Cycles::of(const Json& cycles) {
  next_.clear();
  idOf_.clear();
  placeOf_.clear();
  out_.clear();
  reported_.clear();
  done_.clear();
  onPath_.clear();
  path_.clear();
  edges(cycles.at("_kind").get<int>(), cycles.at("ref").get<std::string>());
  for (const auto& entry : next_)
    if (!done_.count(entry.first)) walk(entry.first);
  return out_;
}

void Cycles::edges(int kind, const std::string& ref) {
  for (int i = 0; i < workspace_.count(); ++i) {
    const Instance& in = workspace_.instance(i);
    if (in.kind < 0 || !workspace_.model().isA(in.kind, kind) || !in.refs.contains(ref)) continue;
    const std::vector<int> to = workspace_.navigate(i, ref);
    for (const Json& written : in.refs.at(ref))
      for (const int t : to) {
        const Instance& target = workspace_.instance(t);
        if (t == i || (target.name != written.get<std::string>() && target.qualified != written.get<std::string>())) continue;
        next_[in.name].push_back(t);
        placeOf_.emplace(std::make_pair(in.name, t), in.refLocations.value(ref, Json::object()).value(written.get<std::string>(), Json()));
        idOf_[in.name] = i;
        idOf_[target.name] = t;
      }
  }
}

void Cycles::walk(const std::string& node) {
  path_.push_back(node);
  onPath_.insert(node);
  const std::vector<int> targets = next_[node];
  for (const int t : targets) {
    const std::string to = workspace_.instance(t).name;
    if (onPath_.count(to))
      found(to);
    else if (!done_.count(to))
      walk(to);
  }
  onPath_.erase(node);
  path_.pop_back();
  done_.insert(node);
}

void Cycles::found(const std::string& to) {
  const std::vector<std::string> cycle(std::find(path_.begin(), path_.end(), to), path_.end());
  std::vector<std::string> key = cycle;
  std::sort(key.begin(), key.end());
  std::string joined;
  for (const std::string& s : key) joined += s + "|";
  if (!reported_.insert(joined).second) return;
  Value v = Value::ofList(Json::array());
  for (const std::string& s : cycle) v.raw.push_back(s);
  v.raw.push_back(to);
  v.entity = idOf_[cycle.front()];
  v.place = placeOf_[std::make_pair(path_.back(), idOf_[to])];  // the edge that closes it, from the path's last
  out_.push_back(v);
}

}  // namespace dd
}  // namespace drift
