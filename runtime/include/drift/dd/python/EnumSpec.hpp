#ifndef DRIFTDOMAIN_DD_PYTHON_ENUMSPEC_HPP
#define DRIFTDOMAIN_DD_PYTHON_ENUMSPEC_HPP

#include <utility>
#include <vector>

namespace drift {
namespace dd {
namespace python {

/// An enum of the domain: each value's Python name and its text.
struct EnumSpec {
  const char* name;
  std::vector<std::pair<const char*, const char*>> values;
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_ENUMSPEC_HPP
