#ifndef DRIFTDOMAIN_DD_PYTHON_ENTITYOBJECT_HPP
#define DRIFTDOMAIN_DD_PYTHON_ENTITYOBJECT_HPP

#include <Python.h>

#include <cstdint>

namespace drift {
namespace dd {
namespace python {

/// An entity as Python holds it: its store's object, kept alive, and its number. Nothing of its value.
struct EntityObject {
  PyObject head;
  PyObject* store;
  std::uint32_t entity;
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_ENTITYOBJECT_HPP
