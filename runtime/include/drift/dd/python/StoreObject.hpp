#ifndef DRIFTDOMAIN_DD_PYTHON_STOREOBJECT_HPP
#define DRIFTDOMAIN_DD_PYTHON_STOREOBJECT_HPP

#include <Python.h>

#include <cstdint>

namespace drift {
namespace dd {
namespace python {

/// A Store as Python holds it: the domain's store, closed when the object goes.
template <class Store>
struct StoreObject {
  PyObject head;
  Store* store;
  const std::uint64_t* writes;  ///< where the store counts what may change a read
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_STOREOBJECT_HPP
