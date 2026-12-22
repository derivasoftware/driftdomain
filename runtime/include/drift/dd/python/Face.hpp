#ifndef DRIFTDOMAIN_DD_PYTHON_FACE_HPP
#define DRIFTDOMAIN_DD_PYTHON_FACE_HPP

#include <Python.h>

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "drift/dd/python/EntityObject.hpp"
#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/KindSpec.hpp"
#include "drift/dd/python/Owned.hpp"
#include "drift/dd/python/StoreObject.hpp"
#include "drift/dd/store/Refusal.hpp"

namespace drift {
namespace dd {
namespace python {

/// What the classes of a module share: its objects, its types, its enums, and how a refusal of the C layer is raised
/// (DS-1364). `Layer` is the domain's: the functions of its C layer by the names every domain's has after its prefix, and
/// its tables. An entity's object is its store and its number: it holds the store alive and nothing of the value.
template <class Layer>
class Face {
 public:
  using Store = typename Layer::Store;

  static inline PyTypeObject* store = nullptr;
  static inline PyTypeObject* entity = nullptr;
  static inline PyTypeObject* refs = nullptr;
  static inline PyTypeObject* finding = nullptr;
  static inline std::vector<PyTypeObject*> kinds;  ///< by the kind's number less one
  static inline std::vector<PyObject*> words;      ///< an enum's members by their texts, a dict each
  static inline std::vector<std::map<std::string, const MemberSpec*, std::less<>>> members;  ///< a kind's by name, its base's with them
  static inline PyObject* named = nullptr;  ///< the module's function that gives an entity by its number: what a pickle calls

  static Store* storeOf(PyObject* self) { return reinterpret_cast<StoreObject<Store>*>(self)->store; }
  static EntityObject* entityOf(PyObject* self) { return reinterpret_cast<EntityObject*>(self); }
  static Store* layerOf(PyObject* entity) { return storeOf(entityOf(entity)->store); }
  static std::uint64_t writesOf(PyObject* entity) { return *reinterpret_cast<StoreObject<Store>*>(entityOf(entity)->store)->writes; }
  static bool isEntity(PyObject* object) { return PyObject_TypeCheck(object, entity); }

  /// A call's status: nothing when it is done, else its Python exception, with what the store says.
  static void held(Store* s, std::int32_t status) {
    if (status == 0) return;
    const char* why = Layer::error(s);
    const Owned message = Owned::of(PyUnicode_DecodeUTF8(why, static_cast<Py_ssize_t>(std::strlen(why)), "replace"));
    PyErr_SetObject(exception(static_cast<store::Status>(status)), message.get());
    throw Raised();
  }
  /// The same of a read: false when the field has no value.
  static bool present(Store* s, std::int32_t status) {
    if (status == static_cast<std::int32_t>(store::Status::Absent)) return false;
    held(s, status);
    return true;
  }

  /// The entity as an object of its kind's class; Entity's for a loaded one of a kind the domain does not declare.
  static Owned wrapped(PyObject* storeObject, std::uint32_t number) {
    int kind = 0;
    held(storeOf(storeObject), Layer::kindOf(storeOf(storeObject), number, &kind));
    return of(kind ? kinds[static_cast<std::size_t>(kind - 1)] : entity, kind, storeObject, number);
  }
  /// An object of a class of that kind, for an entity of the store; 0 for one that is not made yet.
  static Owned of(PyTypeObject* type, int kind, PyObject* storeObject, std::uint32_t number) {
    Owned made = Owned::of(PyType_GenericAlloc(type, 0));
    EntityObject* self = entityOf(made.get());
    self->store = Owned::sharing(storeObject).release();
    self->entity = number;
    self->slots = kind ? Layer::kinds()[static_cast<std::size_t>(kind - 1)].slots : 0;
    return made;
  }

  /// The number of the kind a class is of, or derives from; 0 for Entity itself.
  static int kindOf(PyObject* type) {
    if (!PyType_Check(type) || !PyType_IsSubtype(reinterpret_cast<PyTypeObject*>(type), entity)) Entry::raise(PyExc_TypeError, "a kind is one of the module's classes");
    for (std::size_t i = kinds.size(); i-- > 0;)  // a base is listed before what derives from it
      if (PyType_IsSubtype(reinterpret_cast<PyTypeObject*>(type), kinds[i])) return static_cast<int>(i) + 1;
    return 0;
  }

  /// The ids `give` writes, asked again with room for all when they are more than fit at first.
  template <class Give>
  static std::vector<std::uint32_t> all(Give give) {
    std::vector<std::uint32_t> out(8);
    std::size_t count = give(out.data(), out.size());
    if (count > out.size()) {
      out.resize(count);
      count = give(out.data(), out.size());
    }
    out.resize(count);
    return out;
  }
  static Owned tuple(PyObject* storeObject, const std::vector<std::uint32_t>& entities) {
    Owned out = Owned::of(PyTuple_New(static_cast<Py_ssize_t>(entities.size())));
    for (std::size_t i = 0; i < entities.size(); ++i) Entry::held(PyTuple_SetItem(out.get(), static_cast<Py_ssize_t>(i), wrapped(storeObject, entities[i]).release()));
    return out;
  }

  /// The end of an object of a heap type, which holds its type.
  static void freed(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    reinterpret_cast<freefunc>(PyType_GetSlot(type, Py_tp_free))(self);
    Py_DECREF(type);
  }

 private:
  static PyObject* exception(store::Status status) {
    switch (status) {
      case store::Status::Gone: return PyExc_ReferenceError;
      case store::Status::Member: return PyExc_AttributeError;
      case store::Status::Type:
      case store::Status::Abstract: return PyExc_TypeError;
      case store::Status::Memory: return PyExc_MemoryError;
      case store::Status::Internal: return PyExc_RuntimeError;
      default: return PyExc_ValueError;
    }
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_FACE_HPP
