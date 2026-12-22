#ifndef DRIFTDOMAIN_DD_PYTHON_REFSOBJECT_HPP
#define DRIFTDOMAIN_DD_PYTHON_REFSOBJECT_HPP

#include <Python.h>

#include "drift/dd/python/MemberSpec.hpp"

namespace drift {
namespace dd {
namespace python {

/// A ref that names many as Python holds it: the entity's object, kept alive, and which ref of it.
struct RefsObject {
  PyObject head;
  PyObject* entity;
  const MemberSpec* ref;
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_REFSOBJECT_HPP
