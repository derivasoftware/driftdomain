#include "drift/dd/HeldValues.hpp"

#include <map>
#include <utility>

namespace drift {
namespace dd {

void HeldValues::run() {
  // one walk per held attribute, by its name and type: two kinds that hold one name with two types are two walks
  std::map<std::pair<std::string, std::string>, const AttributeDecl*> held;
  for (int k = 0; k < model_.kindCount(); ++k)
    for (const AttributeDecl& a : model_.kind(k).attributes)
      if (a.held) held.emplace(std::make_pair(a.name, a.type.text), &a);
  if (held.empty()) return;
  const int n = workspace_.count();
  std::vector<int> container(static_cast<std::size_t>(n));
  for (int id = 0; id < n; ++id) container[static_cast<std::size_t>(id)] = workspace_.containerOf(id);
  for (const auto& entry : held) {
    const AttributeDecl& attribute = *entry.second;
    std::vector<int> settled(static_cast<std::size_t>(n), kUnsettled);
    for (int id = 0; id < n; ++id) {
      Instance& in = workspace_.instance(id);
      if (in.kind < 0 || writes(id, attribute)) continue;
      const AttributeDecl* declared = model_.attributeOf(in.kind, attribute.name);
      if (!declared || !declared->held || declared->type.text != attribute.type.text) continue;
      const int from = writer(id, attribute, settled, container);
      if (from >= 0) in.values[attribute.name] = workspace_.instance(from).values.at(attribute.name);  // over a default
    }
  }
}

// iterative: the path up is walked once, and every instance on it is settled with the answer at its top
int HeldValues::writer(int id, const AttributeDecl& held, std::vector<int>& settled, const std::vector<int>& container) const {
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
    if (writes(at, held)) {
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

bool HeldValues::writes(int id, const AttributeDecl& held) const {
  const Instance& in = workspace_.instance(id);
  if (in.kind < 0) return false;
  const AttributeDecl* declared = model_.attributeOf(in.kind, held.name);  // a container that does not is passed through
  return declared && declared->type.text == held.type.text && in.attributes.is_object() && in.attributes.contains(held.name) &&
         in.values.count(held.name);
}

}  // namespace dd
}  // namespace drift
