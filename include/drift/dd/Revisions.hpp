#ifndef DRIFTDOMAIN_DD_REVISIONS_HPP
#define DRIFTDOMAIN_DD_REVISIONS_HPP

#include <optional>
#include <regex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "drift/dd/Model.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// The revisions instance names carry (DS-961): each kind's `revision` suffix pattern and its name pattern (the shape
/// of a name with its revision) compiled once, and every loaded instance of such a kind indexed by its qualified base,
/// the one with the highest revision kept.
class Revisions {
 public:
  Revisions(const Model& model, const Workspace& workspace);

  /// Whether any kind declares a revision; when none, nothing here is asked again.
  bool any() const { return any_; }
  /// Whether `kind`'s names carry a revision.
  bool carried(int kind) const {  // nothing is allocated when no kind carries one (DS-1044)
    return kind >= 0 && static_cast<std::size_t>(kind) < patterns_.size() && patterns_[static_cast<std::size_t>(kind)].has_value();
  }
  /// Where the revision of `name` (bare, or qualified domain:name) starts when it is a pinned name of `kind`: it has
  /// the kind's name pattern and the revision pattern splits it; npos otherwise.
  std::size_t pinned(int kind, const std::string& name) const;
  /// The loaded instance with the highest revision of `qualifiedBase` (domain:base); -1 when none is loaded.
  int latest(const std::string& qualifiedBase) const;
  /// A revision's number: the last run of digits in it, 0 when it has none.
  static long number(const std::string& revision);

 private:
  std::vector<std::optional<std::regex>> patterns_;  ///< per kind: its revision suffix
  std::vector<std::optional<std::regex>> shapes_;    ///< per kind whose names carry a revision: its name pattern
  std::unordered_map<std::string, std::pair<long, int>> latest_;  ///< qualified base -> (revision, instance)
  bool any_ = false;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_REVISIONS_HPP
