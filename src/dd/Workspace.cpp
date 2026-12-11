#include "drift/dd/Workspace.hpp"

#include <algorithm>
#include <utility>

namespace drift {
namespace dd {

int Workspace::add(Instance instance) {
  const int id = count();
  ids_[instance.qualified].push_back(id);
  instances_.push_back(std::move(instance));
  return id;
}

int Workspace::idOf(const std::string& qualified) const {
  const std::vector<int>& ids = idsOf(qualified);
  return ids.empty() ? -1 : ids.front();
}

const std::vector<int>& Workspace::idsOf(const std::string& qualified) const {
  const auto found = ids_.find(qualified);
  return found == ids_.end() ? none_ : found->second;
}

void Workspace::reset() {
  for (Instance& instance : instances_) instance.values.clear();
  relations_.assign(model_.refs().size(), Relation{});
}

std::vector<int> Workspace::navigate(int instance, const std::string& ref) const {
  std::vector<int> out;
  const int kind = this->instance(instance).kind;
  if (kind < 0) return out;  // of no loaded kind: it has no ref
  if (const RefDecl* declared = model_.refOf(kind, ref)) {
    const std::vector<int>* to = relations_[static_cast<std::size_t>(declared->id)].forward(instance);
    if (to) out = *to;
  } else {
    inverse(instance, ref, out);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

void Workspace::inverse(int instance, const std::string& name, std::vector<int>& out) const {
  const int kind = this->instance(instance).kind;
  for (const RefDecl& r : model_.refs()) {
    if (r.inverse != name || !model_.targets(r, kind)) continue;
    const std::vector<int>* from = relations_[static_cast<std::size_t>(r.id)].backward(instance);
    if (from) out.insert(out.end(), from->begin(), from->end());
  }
}

int Workspace::containerOf(int instance) const {
  int holder = -1;
  for (const RefDecl& r : model_.refs()) {
    if (r.base != "contains") continue;
    const std::vector<int>* from = relations_[static_cast<std::size_t>(r.id)].backward(instance);
    if (!from) continue;
    for (const int h : *from)
      if (holder < 0 || h < holder) holder = h;
  }
  return holder;
}

std::vector<int> Workspace::members(int instance) const {
  std::vector<int> out;
  for (const RefDecl& r : model_.refs()) {
    if (r.base != "contains") continue;
    const std::vector<int>* to = relations_[static_cast<std::size_t>(r.id)].forward(instance);
    if (to) out.insert(out.end(), to->begin(), to->end());
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<int> Workspace::written(int instance, const std::string& ref) const {
  const int kind = this->instance(instance).kind;
  const RefDecl* declared = kind < 0 ? nullptr : model_.refOf(kind, ref);
  if (declared == nullptr) return navigate(instance, ref);
  std::vector<int> out;
  if (const std::vector<int>* to = relations_[static_cast<std::size_t>(declared->id)].forward(instance))
    for (const int t : *to)
      if (std::find(out.begin(), out.end(), t) == out.end()) out.push_back(t);
  return out;
}

std::string Workspace::display(int instance, int domain) const {
  const Instance& in = this->instance(instance);
  return domain < 0 || in.domain == domain ? in.name : in.qualified;
}

}  // namespace dd
}  // namespace drift
