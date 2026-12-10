#include "drift/dd/Cycles.hpp"

#include <algorithm>

namespace drift {
namespace dd {

std::vector<Value> Cycles::of(const Json& cycles) {
  next_.clear();
  placeOf_.clear();
  out_.clear();
  reported_.clear();
  done_.clear();
  onPath_.clear();
  path_.clear();
  edges(cycles.at("_kind").get<int>(), cycles.at("ref").get<std::string>());
  for (const auto& entry : next_)
    if (!done_.count(std::get<2>(entry.first))) walk(std::get<2>(entry.first));
  return out_;
}

Cycles::Order Cycles::order(int instance) const {
  const Instance& in = workspace_.instance(instance);
  return {in.name, in.qualified, instance};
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
        next_[order(i)].push_back(t);
        placeOf_.emplace(std::make_pair(i, t), in.refLocations.value(ref, Json::object()).value(written.get<std::string>(), Json()));
      }
  }
}

void Cycles::walk(int node) {
  path_.push_back(node);
  onPath_.insert(node);
  const auto out = next_.find(order(node));
  const std::vector<int> targets = out == next_.end() ? std::vector<int>{} : out->second;
  for (const int t : targets) {
    if (onPath_.count(t))
      found(t);
    else if (!done_.count(t))
      walk(t);
  }
  onPath_.erase(node);
  path_.pop_back();
  done_.insert(node);
}

void Cycles::found(int to) {
  const std::vector<int> cycle(std::find(path_.begin(), path_.end(), to), path_.end());
  std::vector<int> key = cycle;
  std::sort(key.begin(), key.end());
  if (!reported_.insert(key).second) return;
  Value v = Value::ofList(Json::array());
  for (const int i : cycle) v.raw.push_back(workspace_.instance(i).name);
  v.raw.push_back(workspace_.instance(to).name);
  v.entity = cycle.front();
  v.place = placeOf_[std::make_pair(path_.back(), to)];  // the edge that closes it, from the path's last
  out_.push_back(v);
}

}  // namespace dd
}  // namespace drift
