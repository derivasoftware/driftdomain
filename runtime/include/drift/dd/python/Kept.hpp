#ifndef DRIFTDOMAIN_DD_PYTHON_KEPT_HPP
#define DRIFTDOMAIN_DD_PYTHON_KEPT_HPP

#include <Python.h>

#include <cstddef>
#include <cstdint>

#include "drift/dd/python/EntityObject.hpp"
#include "drift/dd/python/Owned.hpp"

namespace drift {
namespace dd {
namespace python {

/// What an entity's object keeps of what it read, each in its slot, good while the store's count of writes is the one it
/// was read at (DS-1373). Only values nobody can change are kept, never an entity: two that named each other would keep
/// each other for good.
class Kept {
 public:
  static constexpr int kName = 0;  ///< the slot of the entity's name

  /// One more reference to what is kept; nullptr for nothing.
  static PyObject* again(const EntityObject& self, std::uint64_t writes, int slot) {
    if (!self.kept || self.seen != writes || slot < 0) return nullptr;
    PyObject* value = self.kept[slot];
    Py_XINCREF(value);
    return value;
  }
  static Owned keep(EntityObject& self, std::uint64_t writes, int slot, Owned value) {
    if (slot < 0 || slot >= self.slots) return value;
    if (!self.kept) {
      self.kept = static_cast<PyObject**>(PyMem_Calloc(static_cast<std::size_t>(self.slots), sizeof(PyObject*)));
      if (!self.kept) return value;  // kept only when there is room
    } else if (self.seen != writes) {
      forget(self);
    }
    self.seen = writes;
    PyObject* before = self.kept[slot];
    self.kept[slot] = Owned::sharing(value.get()).release();
    Py_XDECREF(before);
    return value;
  }
  /// The end of the object.
  static void free(EntityObject& self) {
    if (!self.kept) return;
    forget(self);
    PyMem_Free(self.kept);
    self.kept = nullptr;
  }

 private:
  static void forget(EntityObject& self) {
    for (int i = 0; i < self.slots; ++i) {
      PyObject* value = self.kept[i];
      self.kept[i] = nullptr;
      Py_XDECREF(value);
    }
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_KEPT_HPP
