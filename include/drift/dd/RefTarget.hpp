#ifndef DRIFTDOMAIN_DD_REFTARGET_HPP
#define DRIFTDOMAIN_DD_REFTARGET_HPP

#include <cstddef>

namespace drift {
namespace dd {

/// One kind a ref names (DS-956): its id, the domain a bare instance name resolves in, and where its qualified
/// name sits in the ref's targetText (kept there once, not copied).
struct RefTarget {
  int kind = -1;          ///< the kind's id; -1 while its domain is not loaded (an open target)
  int domain = -1;        ///< the kind's domain
  std::size_t from = 0;   ///< its qualified name's first character in the ref's targetText
  std::size_t size = 0;   ///< its qualified name's length
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_REFTARGET_HPP
