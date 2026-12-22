#ifndef DRIFTDOMAIN_DD_PYTHON_REFSTYPE_HPP
#define DRIFTDOMAIN_DD_PYTHON_REFSTYPE_HPP

#include <Python.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/Face.hpp"
#include "drift/dd/python/RefsObject.hpp"
#include "drift/dd/python/Values.hpp"

namespace drift {
namespace dd {
namespace python {

/// A ref that names many, as Python uses it: a sequence of the entities it names now, with add, remove and clear. It holds
/// no copy: each use reads the store.
template <class Layer>
class RefsType {
  using F = Face<Layer>;

 public:
  static Owned made(PyObject* entity, const MemberSpec& ref) {
    Owned out = Owned::of(PyType_GenericAlloc(F::refs, 0));
    of(out.get())->entity = Owned::sharing(entity).release();
    of(out.get())->ref = &ref;
    return out;
  }

  static std::vector<std::uint32_t> targets(PyObject* entity, int ref) {
    auto* s = F::layerOf(entity);
    return F::all([&](std::uint32_t* out, std::size_t room) {
      std::size_t count = 0;
      F::held(s, Layer::targets(s, F::entityOf(entity)->entity, ref, out, room, &count));
      return count;
    });
  }
  static Owned tuple(PyObject* entity, int ref) { return F::tuple(F::entityOf(entity)->store, targets(entity, ref)); }

  /// The ref names a target more: an entity of its store, or a name, which may name nothing yet.
  static void add(PyObject* entity, int ref, PyObject* target) { either(entity, ref, target, Layer::add, Layer::addName); }
  static void remove(PyObject* entity, int ref, PyObject* target) { either(entity, ref, target, Layer::remove, Layer::removeName); }
  static void clear(PyObject* entity, int ref) { F::held(F::layerOf(entity), Layer::clear(F::layerOf(entity), F::entityOf(entity)->entity, ref)); }

  /// The ref names that target and no other; when it is refused, what it named.
  static void one(PyObject* entity, int ref, PyObject* target) {
    add(entity, ref, target);
    clear(entity, ref);
    add(entity, ref, target);
  }
  /// The ref names those entities, in their order, and no other; when one is refused, what it named.
  static void many(PyObject* entity, int ref, PyObject* targets_) {
    const Owned wanted = assigned(targets_);
    const std::vector<std::uint32_t> before = targets(entity, ref);
    const Py_ssize_t size = PyTuple_Size(wanted.get());
    Py_ssize_t added = 0;
    try {
      for (; added < size; ++added) add(entity, ref, PyTuple_GetItem(wanted.get(), added));
    } catch (...) {
      auto* s = F::layerOf(entity);
      for (Py_ssize_t i = 0; i < added; ++i) {
        const std::uint32_t target = F::entityOf(PyTuple_GetItem(wanted.get(), i))->entity;
        if (std::find(before.begin(), before.end(), target) == before.end()) Layer::remove(s, F::entityOf(entity)->entity, ref, target);
      }
      throw;
    }
    clear(entity, ref);
    for (Py_ssize_t i = 0; i < size; ++i) add(entity, ref, PyTuple_GetItem(wanted.get(), i));
  }

  /// The same of an entity just made, whose ref names nothing.
  static void first(PyObject* entity, int ref, PyObject* targets_) {
    const Owned wanted = assigned(targets_);
    for (Py_ssize_t i = 0; i < PyTuple_Size(wanted.get()); ++i) add(entity, ref, PyTuple_GetItem(wanted.get(), i));
  }

  static PyTypeObject* type() {
    static PyMethodDef methods[] = {
        {"add", [](PyObject* self, PyObject* target) { return changed([&] { add(of(self)->entity, of(self)->ref->number, target); }); }, METH_O,
         "Names the target too: an entity, or a name, which may name nothing yet."},
        {"remove", [](PyObject* self, PyObject* target) { return changed([&] { remove(of(self)->entity, of(self)->ref->number, target); }); }, METH_O,
         "Names the target no more; nothing when it did not."},
        {"clear", [](PyObject* self, PyObject*) { return changed([&] { clear(of(self)->entity, of(self)->ref->number); }); }, METH_NOARGS, "Names nothing."},
        {nullptr, nullptr, 0, nullptr}};
    PyType_Slot slots[] = {{Py_tp_doc, const_cast<char*>("The entities a ref names, in the order written, read from the store at each use.")},
                           {Py_tp_dealloc, reinterpret_cast<void*>(dealloc)},
                           {Py_tp_methods, methods},
                           {Py_tp_iter, reinterpret_cast<void*>(iter)},
                           {Py_tp_repr, reinterpret_cast<void*>(repr)},
                           {Py_tp_richcompare, reinterpret_cast<void*>(compare)},
                           {Py_tp_hash, reinterpret_cast<void*>(PyObject_HashNotImplemented)},
                           {Py_sq_length, reinterpret_cast<void*>(length)},
                           {Py_sq_item, reinterpret_cast<void*>(item)},
                           {0, nullptr}};
    PyType_Spec spec = {Layer::kRefs, sizeof(RefsObject), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION, slots};
    PyObject* made = Owned::of(PyType_FromSpec(&spec)).release();
    return reinterpret_cast<PyTypeObject*>(made);
  }

 private:
  static RefsObject* of(PyObject* self) { return reinterpret_cast<RefsObject*>(self); }
  static Owned now(PyObject* self) { return tuple(of(self)->entity, of(self)->ref->number); }

  // what a ref that names many is assigned, as a tuple of entities
  static Owned assigned(PyObject* targets_) {
    if (PyUnicode_Check(targets_)) Entry::raise(PyExc_TypeError, "a ref that names many is assigned its entities, not a text");
    Owned wanted = Owned::of(PySequence_Tuple(targets_));
    for (Py_ssize_t i = 0; i < PyTuple_Size(wanted.get()); ++i)
      if (!F::isEntity(PyTuple_GetItem(wanted.get(), i))) Entry::raise(PyExc_TypeError, "a ref that names many is assigned entities; add takes a name");
    return wanted;
  }

  template <class Work>
  static PyObject* changed(Work work) {
    return Entry::object([&] {
      work();
      return Owned::sharing(Py_None);
    });
  }

  template <class ByEntity, class ByName>
  static void either(PyObject* entity, int ref, PyObject* target, ByEntity byEntity, ByName byName) {
    auto* s = F::layerOf(entity);
    const std::uint32_t self = F::entityOf(entity)->entity;
    if (F::isEntity(target)) {
      if (F::entityOf(target)->store != F::entityOf(entity)->store) Entry::raise(PyExc_ValueError, "the target is an entity of another store");
      return F::held(s, byEntity(s, self, ref, F::entityOf(target)->entity));
    }
    if (!PyUnicode_Check(target)) Entry::raise(PyExc_TypeError, "a target is an entity or a name");
    const std::string_view name = Values::bytes(target);
    F::held(s, byName(s, self, ref, name.data(), name.size()));
  }

  static void dealloc(PyObject* self) {
    Py_XDECREF(of(self)->entity);
    F::freed(self);
  }
  static PyObject* iter(PyObject* self) {
    return Entry::object([&] { return Owned::of(PyObject_GetIter(now(self).get())); });
  }
  static PyObject* repr(PyObject* self) {
    return Entry::object([&] { return Owned::of(PyObject_Repr(Owned::of(PySequence_List(now(self).get())).get())); });
  }
  static Py_ssize_t length(PyObject* self) {
    return Entry::number([&] { return PyTuple_Size(now(self).get()); });
  }
  static PyObject* item(PyObject* self, Py_ssize_t at) {
    return Entry::object([&] { return Owned::of(PySequence_GetItem(now(self).get(), at)); });
  }
  static PyObject* compare(PyObject* self, PyObject* other, int op) {
    return Entry::object([&] {
      const bool sequence = PyList_Check(other) || PyTuple_Check(other) || Py_TYPE(other) == F::refs;
      if (!sequence || (op != Py_EQ && op != Py_NE)) return Owned::sharing(Py_NotImplemented);
      return Owned::of(PyObject_RichCompare(now(self).get(), Owned::of(PySequence_Tuple(other)).get(), op));
    });
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_REFSTYPE_HPP
