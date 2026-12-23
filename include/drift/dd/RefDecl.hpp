#ifndef DRIFTDOMAIN_DD_REFDECL_HPP
#define DRIFTDOMAIN_DD_REFDECL_HPP

#include <string>
#include <vector>

#include "drift/core/finding/Location.hpp"
#include "drift/dd/RefTarget.hpp"

namespace drift {
namespace dd {

/// A ref an entity, a trait or a layer declares: one relation table, whichever kinds have it. It names one target
/// kind, several (`a | b`), or any kind (`*`).
struct RefDecl {
  int id = -1;                           ///< its relation table's place
  std::string name;
  std::string targetText;           ///< the named kinds, qualified, joined by | as the generator prints them; * for any
  std::vector<RefTarget> targets;   ///< each named kind in written order; empty for any kind
  bool anyKind = false;             ///< `*`: any instance is a target
  int domain = -1;                  ///< for `*`, where a bare instance name resolves: the declaring domain; -1 outside any
  int min = 0;
  int max = -1;             ///< -1: no bound (*)
  std::string base;
  std::string inverse;      ///< empty: none
  bool ordered = false;     ///< a contains ref whose targets are known by their place (DS-1044)
  bool derived = false;     ///< made from other relations, not written (DS-1084)
  drift::core::finding::Location location;  ///< where it is written; no file when the document does not say

  /// The `k`th named kind, qualified.
  std::string kindText(std::size_t k) const { return targetText.substr(targets[k].from, targets[k].size); }
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_REFDECL_HPP
