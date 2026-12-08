#include "drift/dd/HeldValues.hpp"

#include <set>

namespace drift {
namespace dd {

namespace {
constexpr int kUnsettled = -2;  // not asked yet
constexpr int kAsking = -3;     // on the way up: met again, the tree has a cycle there
}  // namespace

void HeldValues::run() {
  std::set<std::string> held;
  for (int k = 0; k < model_.kindCount(); ++k)
    for (const AttributeDecl& a : model_.kind(k).attributes)
      if (a.held) held.insert(a.name);
  if (held.empty()) return;
  const int n = workspace_.count();
  std::vector<int> container(static_cast<std::size_t>(n));
  for (int id = 0; id < n; ++id) container[static_cast<std::size_t>(id)] = workspace_.containerOf(id);
  for (const std::string& attribute : held) {
    std::vector<int> settled(static_cast<std::size_t>(n), kUnsettled);
    for (int id = 0; id < n; ++id) {
      Instance& in = workspace_.instance(id);
      if (in.kind < 0 || writes(id, attribute)) continue;
      const AttributeDecl* declared = model_.attributeOf(in.kind, attribute);
      if (!declared || !declared->held) continue;
      const int from = writer(id, attribute, settled, container);
      if (from >= 0) in.values[attribute] = workspace_.instance(from).values.at(attribute);  // over a default
    }
  }
}

// iterative: the path up is walked once, and every instance on it is settled with the answer at its top
int HeldValues::writer(int id, const std::string& attribute, std::vector<int>& settled, const std::vector<int>& container) const {
  std::vector<int> path;
  int at = id;
  int found = -1;
  while (true) {
    if (at < 0) break;
    const int known = settled[static_cast<std::size_t>(at)];
    if (known == kAsking) break;  // a cycle: nothing written above it holds
    if (known != kUnsettled) {
      found = known;
      break;
    }
    if (writes(at, attribute)) {
      found = at;
      settled[static_cast<std::size_t>(at)] = at;
      break;
    }
    settled[static_cast<std::size_t>(at)] = kAsking;
    path.push_back(at);
    at = container[static_cast<std::size_t>(at)];
  }
  for (const int p : path) settled[static_cast<std::size_t>(p)] = found;
  return found;
}

bool HeldValues::writes(int id, const std::string& attribute) const {
  const Instance& in = workspace_.instance(id);
  return in.attributes.is_object() && in.attributes.contains(attribute) && in.values.count(attribute);
}

}  // namespace dd
}  // namespace drift
