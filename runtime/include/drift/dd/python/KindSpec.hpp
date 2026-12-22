#ifndef DRIFTDOMAIN_DD_PYTHON_KINDSPEC_HPP
#define DRIFTDOMAIN_DD_PYTHON_KINDSPEC_HPP

#include <vector>

#include "drift/dd/python/MemberSpec.hpp"

namespace drift {
namespace dd {
namespace python {

/// A kind's class, listed at the kind's number less one, its base before it.
struct KindSpec {
  const char* name;  ///< module.Class
  int base;          ///< its parent's place, -1 for Entity
  const char* doc;
  std::vector<MemberSpec> members;  ///< its own, not its base's
  int slots = 0;                    ///< how many places its objects keep what they read in, its base's with them
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_KINDSPEC_HPP
