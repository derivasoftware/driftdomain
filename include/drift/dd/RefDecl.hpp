#ifndef DRIFTDOMAIN_DD_REFDECL_HPP
#define DRIFTDOMAIN_DD_REFDECL_HPP

#include <string>

namespace drift {
namespace dd {

/// A ref an entity, a trait or a layer declares: one relation table, whichever kinds have it.
struct RefDecl {
  int id = -1;              ///< its relation table's place
  std::string name;
  std::string targetText;   ///< the target, qualified (domain:entity)
  int target = -1;          ///< the target kind's id; -1 when its domain is not loaded (an open target)
  int targetDomain = -1;    ///< where a bare instance name it writes resolves
  int min = 0;
  int max = -1;             ///< -1: no bound (*)
  std::string base;
  std::string inverse;      ///< empty: none
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_REFDECL_HPP
