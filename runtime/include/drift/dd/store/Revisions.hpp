#ifndef DRIFTDOMAIN_DD_STORE_REVISIONS_HPP
#define DRIFTDOMAIN_DD_STORE_REVISIONS_HPP

#include <cstddef>
#include <initializer_list>
#include <map>
#include <optional>
#include <regex>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/Instance.hpp"
#include "drift/dd/store/QualifiedRoot.hpp"

namespace drift {
namespace dd {
namespace store {

/// The kinds whose names carry a revision and, over the loaded instances, the highest revision of each base, as the
/// engine's Revisions (DS-961): a pinned name has its kind's name pattern and its revision pattern splits it.
class Revisions {
 public:
  /// The kind's names carry a revision: `shape` is its name pattern, `revision` where the revision starts.
  void carry(int kind, const std::string& shape, const std::string& revision) {
    const std::size_t k = static_cast<std::size_t>(kind);
    if (patterns_.size() <= k) {
      patterns_.resize(k + 1);
      shapes_.resize(k + 1);
    }
    patterns_[k].emplace(revision);
    shapes_[k].emplace(shape);
  }

  bool carried(int kind) const {
    return kind >= 0 && static_cast<std::size_t>(kind) < patterns_.size() && patterns_[static_cast<std::size_t>(kind)].has_value();
  }

  /// Where the revision of `name` (bare, or domain:name) starts when it is a pinned name of `kind`; npos otherwise.
  std::size_t pinned(int kind, const std::string& name) const {
    if (!carried(kind)) return std::string::npos;
    // its local part, after its domain and its spec, each by the one split rule; a path's :: is neither (DS-957)
    const std::size_t from = name.size() - QualifiedRoot::local(name).size();
    const std::string bare = name.substr(from);
    std::smatch m;
    if (!std::regex_search(bare, *shapes_[static_cast<std::size_t>(kind)]) ||
        !std::regex_search(bare, m, *patterns_[static_cast<std::size_t>(kind)]) || m.position(0) == 0)
      return std::string::npos;
    return from + static_cast<std::size_t>(m.position(0));
  }

  /// The highest revision loaded of each qualified base; the first loaded wins a tie.
  void index(const std::vector<Instance>& instances) {
    latest_.clear();
    for (std::size_t i = 0; i < instances.size(); ++i) add(instances[i], static_cast<int>(i));
  }

  /// One instance more, with its id: whether it is the first of its base, so no name written before reads otherwise.
  bool add(const Instance& in, int id) {
    const std::size_t at = pinned(in.kind, in.name);
    if (at == std::string::npos) return true;  // not of its kind's shape: E-NAME-PATTERN tells it
    const long revision = number(in.name.substr(at));
    const std::string base = in.domain + ":" + in.name.substr(0, at);
    const auto found = latest_.find(base);
    if (found == latest_.end() || revision > found->second.first) {
      const bool first = found == latest_.end();
      latest_[base] = {revision, id};
      return first;
    }
    return false;
  }

  /// The instance with the highest revision of a base a ref writes: qualified as written, else bare in each of the
  /// ref's domains in turn; -1 when none is loaded.
  int latest(const std::string& base, std::initializer_list<const char*> domains) const {
    if (!QualifiedRoot::of(base).empty()) return of(base);
    for (const char* d : domains) {
      const int to = of(std::string(d) + ":" + base);
      if (to >= 0) return to;
    }
    return -1;
  }

  /// A revision's number: its last run of digits, 0 when it has none.
  static long number(const std::string& revision) {
    std::size_t end = revision.find_last_of("0123456789");
    if (end == std::string::npos) return 0;
    std::size_t start = end;
    while (start > 0 && revision[start - 1] >= '0' && revision[start - 1] <= '9') --start;
    long n = 0;
    for (std::size_t c = start; c <= end && c - start < 18; ++c) n = n * 10 + (revision[c] - '0');
    return n;
  }

 private:
  int of(const std::string& qualifiedBase) const {
    const auto found = latest_.find(qualifiedBase);
    return found == latest_.end() ? -1 : found->second.second;
  }

  std::vector<std::optional<std::regex>> patterns_;
  std::vector<std::optional<std::regex>> shapes_;
  std::map<std::string, std::pair<long, int>> latest_;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_REVISIONS_HPP
