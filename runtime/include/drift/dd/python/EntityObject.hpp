#ifndef DRIFTDOMAIN_DD_PYTHON_ENTITYOBJECT_HPP
#define DRIFTDOMAIN_DD_PYTHON_ENTITYOBJECT_HPP

#include <Python.h>

#include <cstdint>

namespace drift {
namespace dd {
namespace python {

/// An entity as Python holds it: its store's object, kept alive, and its number. What it read of its value
/// it keeps while nothing is written (Kept).
struct EntityObject {
  PyObject head;
  PyObject* store;
  std::uint32_t entity;
  int slots;            ///< the places of `kept`; 0 for an entity that keeps nothing
  std::uint64_t seen;   ///< the store's count of writes when what it keeps was read
  PyObject** kept;      ///< by slot, nullptr for what was not read; none until the first read
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_ENTITYOBJECT_HPP
