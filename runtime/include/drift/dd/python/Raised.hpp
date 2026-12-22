#ifndef DRIFTDOMAIN_DD_PYTHON_RAISED_HPP
#define DRIFTDOMAIN_DD_PYTHON_RAISED_HPP

namespace drift {
namespace dd {
namespace python {

/// Thrown when a Python call failed and left its exception set: the entry point it reaches gives Python its failure.
struct Raised {};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_RAISED_HPP
