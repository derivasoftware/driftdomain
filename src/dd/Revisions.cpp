#include "drift/dd/Revisions.hpp"

#include "drift/dd/store/QualifiedRoot.hpp"

namespace drift {
namespace dd {

Revisions::Revisions(const Model& model, const Workspace& workspace) {
  for (int k = 0; k < model.kindCount() && !any_; ++k) any_ = model.kind(k).revision.has_value();
  if (!any_) return;  // nothing allocated: a domain without revisions pays one pass over its kinds
  patterns_.resize(static_cast<std::size_t>(model.kindCount()));
  shapes_.resize(static_cast<std::size_t>(model.kindCount()));
  for (int k = 0; k < model.kindCount(); ++k)
    if (model.kind(k).revision) {  // the loader holds such a kind to a name pattern
      patterns_[static_cast<std::size_t>(k)].emplace(*model.kind(k).revision);
      shapes_[static_cast<std::size_t>(k)].emplace(*model.kind(k).pattern);
    }
  for (int i = 0; i < workspace.count(); ++i) {
    const Instance& in = workspace.instance(i);
    if (!carried(in.kind)) continue;
    const std::size_t at = pinned(in.kind, in.name);
    if (at == std::string::npos) continue;  // not of its kind's shape: E-NAME-PATTERN tells it
    const long revision = number(in.name.substr(at));
    const std::string base = model.domain(in.domain).name + ":" + in.name.substr(0, at);
    const auto found = latest_.find(base);
    if (found == latest_.end() || revision > found->second.first) latest_[base] = {revision, i};
  }
}

std::size_t Revisions::pinned(int kind, const std::string& name) const {
  if (!carried(kind)) return std::string::npos;
  // its local part, after its domain and its spec, each by the one split rule; a path's :: is neither (DS-957)
  const std::size_t from = name.size() - drift::dd::store::QualifiedRoot::local(name).size();
  const std::string bare = name.substr(from);
  std::smatch m;
  if (!std::regex_search(bare, *shapes_[static_cast<std::size_t>(kind)]) ||
      !std::regex_search(bare, m, *patterns_[static_cast<std::size_t>(kind)]) || m.position(0) == 0)
    return std::string::npos;
  return from + static_cast<std::size_t>(m.position(0));
}

int Revisions::latest(const std::string& qualifiedBase) const {
  const auto found = latest_.find(qualifiedBase);
  return found == latest_.end() ? -1 : found->second.second;
}

long Revisions::number(const std::string& revision) {
  std::size_t end = revision.find_last_of("0123456789");
  if (end == std::string::npos) return 0;
  std::size_t start = end;
  while (start > 0 && revision[start - 1] >= '0' && revision[start - 1] <= '9') --start;
  long n = 0;
  for (std::size_t c = start; c <= end && c - start < 18; ++c) n = n * 10 + (revision[c] - '0');
  return n;
}

}  // namespace dd
}  // namespace drift
