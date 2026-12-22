#ifndef DRIFTDOMAIN_DD_PYTHON_ENTITYTYPE_HPP
#define DRIFTDOMAIN_DD_PYTHON_ENTITYTYPE_HPP

#include <Python.h>

#include <cstdint>
#include <string>
#include <vector>

#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/Face.hpp"
#include "drift/dd/python/RefsType.hpp"
#include "drift/dd/python/Values.hpp"

namespace drift {
namespace dd {
namespace python {

/// Entity and the class of each kind: made in a store by its name and its members, which are its properties, read from
/// and written to the store.
template <class Layer>
class EntityType {
  using F = Face<Layer>;
  using Form = MemberSpec::Form;

 public:
  static PyTypeObject* type() {
    static PyGetSetDef own[] = {{"name", name, nullptr, "Its name in its domain.", nullptr}, {nullptr, nullptr, nullptr, nullptr, nullptr}};
    PyType_Slot slots[] = {{Py_tp_doc, const_cast<char*>("An entity of a store. It is a reference: what it reads and writes is the store's.")},
                           {Py_tp_new, reinterpret_cast<void*>(create)},
                           {Py_tp_dealloc, reinterpret_cast<void*>(dealloc)},
                           {Py_tp_getset, own},
                           {Py_tp_str, reinterpret_cast<void*>(str)},
                           {Py_tp_repr, reinterpret_cast<void*>(repr)},
                           {Py_tp_richcompare, reinterpret_cast<void*>(compare)},
                           {Py_tp_hash, reinterpret_cast<void*>(hash)},
                           {0, nullptr}};
    PyType_Spec spec = {Layer::kEntity, sizeof(EntityObject), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE, slots};
    PyObject* made = Owned::of(PyType_FromSpec(&spec)).release();
    return reinterpret_cast<PyTypeObject*>(made);
  }

  /// A kind's class, over its base's; `kind` and its properties last as long as the module.
  static PyTypeObject* type(const KindSpec& kind, std::vector<PyGetSetDef>& properties) {
    for (const MemberSpec& m : kind.members)
      properties.push_back({m.name, get, m.form == Form::Inverse ? nullptr : set, nullptr, const_cast<MemberSpec*>(&m)});
    properties.push_back({nullptr, nullptr, nullptr, nullptr, nullptr});
    PyType_Slot slots[] = {{Py_tp_doc, const_cast<char*>(kind.doc)}, {Py_tp_getset, properties.data()}, {0, nullptr}};
    PyType_Spec spec = {kind.name, sizeof(EntityObject), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE, slots};
    PyTypeObject* base = kind.base < 0 ? F::entity : F::kinds[static_cast<std::size_t>(kind.base)];
    const Owned bases = Owned::of(PyTuple_Pack(1, base));
    PyObject* made = Owned::of(PyType_FromSpecWithBases(&spec, bases.get())).release();
    return reinterpret_cast<PyTypeObject*>(made);
  }

 private:
  static PyObject* create(PyTypeObject* type, PyObject* arguments, PyObject* members) {
    return Entry::object([&] {
      if (PyTuple_Size(arguments) != 2) Entry::raise(PyExc_TypeError, "an entity is made of its store and its name, then its members by name");
      PyObject *in = PyTuple_GetItem(arguments, 0), *named = PyTuple_GetItem(arguments, 1);
      if (!PyObject_TypeCheck(in, F::store)) Entry::raise(PyExc_TypeError, "an entity is made in a Store");
      if (!PyUnicode_Check(named)) Entry::raise(PyExc_TypeError, "an entity's name is a text");
      const int kind = F::kindOf(reinterpret_cast<PyObject*>(type));
      if (kind == 0) Entry::raise(PyExc_TypeError, "Entity is no kind: an entity is made of a kind's class");
      Owned self = Owned::of(PyType_GenericAlloc(type, 0));
      F::entityOf(self.get())->store = Owned::sharing(in).release();
      const std::string_view name = Values::bytes(named);
      auto* s = F::storeOf(in);
      std::uint32_t number = 0;
      F::held(s, Layer::create(s, kind, name.data(), name.size(), &number));
      F::entityOf(self.get())->entity = number;
      PyObject *key = nullptr, *value = nullptr;
      for (Py_ssize_t at = 0; members && PyDict_Next(members, &at, &key, &value);)
        if (PyObject_SetAttr(self.get(), key, value) < 0) {
          PyObject *what = nullptr, *why = nullptr, *where = nullptr;
          PyErr_Fetch(&what, &why, &where);
          Layer::destroy(s, number);  // none of it is made
          PyErr_Restore(what, why, where);
          if (PyErr_ExceptionMatches(PyExc_AttributeError)) PyErr_Format(PyExc_TypeError, "%s has no member %U to give a value", Layer::kinds()[static_cast<std::size_t>(kind - 1)].name, key);
          throw Raised();
        }
      return self;
    });
  }

  static void dealloc(PyObject* self) {
    Py_XDECREF(F::entityOf(self)->store);
    F::freed(self);
  }

  static Owned nameOf(PyObject* self) {
    typename Layer::Text text{};
    F::held(F::layerOf(self), Layer::nameOf(F::layerOf(self), F::entityOf(self)->entity, &text));
    return Values::text({text.data, text.size});
  }
  static PyObject* name(PyObject* self, void* closure) {
    static_cast<void>(closure);
    return Entry::object([&] { return nameOf(self); });
  }
  static PyObject* str(PyObject* self) {
    return Entry::object([&] { return nameOf(self); });
  }
  static PyObject* repr(PyObject* self) {
    return Entry::object([&] {
      const Owned type = Owned::of(PyObject_GetAttrString(reinterpret_cast<PyObject*>(Py_TYPE(self)), "__name__"));
      typename Layer::Text text{};
      if (Layer::nameOf(F::layerOf(self), F::entityOf(self)->entity, &text) != 0) return Owned::of(PyUnicode_FromFormat("<%U, deleted>", type.get()));
      return Owned::of(PyUnicode_FromFormat("<%U %U>", type.get(), Values::text({text.data, text.size}).get()));
    });
  }
  static PyObject* compare(PyObject* self, PyObject* other, int op) {
    return Entry::object([&] {
      if (!F::isEntity(other) || (op != Py_EQ && op != Py_NE)) return Owned::sharing(Py_NotImplemented);
      const auto *a = F::entityOf(self), *b = F::entityOf(other);
      return Owned::of(PyBool_FromLong((a->store == b->store && a->entity == b->entity) == (op == Py_EQ)));
    });
  }
  static Py_hash_t hash(PyObject* self) {
    const auto at = reinterpret_cast<std::uintptr_t>(F::entityOf(self)->store) >> 4;
    const auto mixed = static_cast<Py_hash_t>(at * 1000003u ^ F::entityOf(self)->entity);
    return mixed == -1 ? -2 : mixed;
  }

  // ---- the members -----------------------------------------------------------------------------------------------
  static PyObject* get(PyObject* self, void* closure) {
    return Entry::object([&] { return read(self, *static_cast<const MemberSpec*>(closure)); });
  }
  static int set(PyObject* self, PyObject* value, void* closure) {
    return Entry::status([&] {
      const MemberSpec& m = *static_cast<const MemberSpec*>(closure);
      if (m.form == Form::One || m.form == Form::Many) related(self, m, value);
      else written(self, m, value);
    });
  }

  static Owned read(PyObject* self, const MemberSpec& m) {
    auto* s = F::layerOf(self);
    const std::uint32_t e = F::entityOf(self)->entity;
    PyObject* words = m.words < 0 ? nullptr : F::words[static_cast<std::size_t>(m.words)];
    switch (m.form) {
      case Form::Text: {
        typename Layer::Text text{};
        if (!F::present(s, Layer::getText(s, e, m.number, &text))) return Owned::sharing(Py_None);
        Owned value = Values::text({text.data, text.size});
        PyObject* word = words ? PyDict_GetItemWithError(words, value.get()) : nullptr;
        return word ? Owned::sharing(word) : std::move(value);
      }
      case Form::Int: {
        std::int64_t value = 0;
        if (!F::present(s, Layer::getInt(s, e, m.number, &value))) return Owned::sharing(Py_None);
        return Owned::of(PyLong_FromLongLong(value));
      }
      case Form::Float: {
        double value = 0;
        if (!F::present(s, Layer::getFloat(s, e, m.number, &value))) return Owned::sharing(Py_None);
        return Owned::of(PyFloat_FromDouble(value));
      }
      case Form::Bool: {
        std::int32_t value = 0;
        if (!F::present(s, Layer::getBool(s, e, m.number, &value))) return Owned::sharing(Py_None);
        return Owned::of(PyBool_FromLong(value));
      }
      case Form::One: {
        const std::vector<std::uint32_t> targets = RefsType<Layer>::targets(self, m.number);
        return targets.empty() ? Owned::sharing(Py_None) : F::wrapped(F::entityOf(self)->store, targets.front());
      }
      case Form::Many: return RefsType<Layer>::made(self, m);
      case Form::Inverse:
        return F::tuple(F::entityOf(self)->store, F::all([&](std::uint32_t* out, std::size_t room) {
          std::size_t count = 0;
          F::held(s, Layer::sources(s, e, m.number, out, room, &count));
          return count;
        }));
      default: {
        typename Layer::Text json{};
        if (!F::present(s, Layer::getJson(s, e, m.number, &json))) return Owned::sharing(Py_None);
        return Values::read({json.data, json.size}, m.form, words);
      }
    }
  }

  // no value, del or None: a ref names nothing, a field has its default or none; None is refused where there is a default
  static void related(PyObject* self, const MemberSpec& m, PyObject* value) {
    if (!value || (value == Py_None && m.form == Form::One)) RefsType<Layer>::clear(self, m.number);
    else if (m.form == Form::One) RefsType<Layer>::one(self, m.number, value);
    else RefsType<Layer>::many(self, m.number, value);
  }
  static void written(PyObject* self, const MemberSpec& m, PyObject* value) {
    auto* s = F::layerOf(self);
    const std::uint32_t e = F::entityOf(self)->entity;
    if (!value || (value == Py_None && !m.defaulted)) return F::held(s, Layer::unset(s, e, m.number));
    // the value given as what it is: the store says whether the field takes it
    if (PyBool_Check(value)) return F::held(s, Layer::setBool(s, e, m.number, value == Py_True));
    if (PyLong_Check(value)) {
      const long long number = PyLong_AsLongLong(value);
      if (number == -1 && PyErr_Occurred()) throw Raised();
      return F::held(s, Layer::setInt(s, e, m.number, number));
    }
    if (PyFloat_Check(value)) return F::held(s, Layer::setFloat(s, e, m.number, PyFloat_AsDouble(value)));
    if (PyUnicode_Check(value)) {
      const std::string_view text = Values::bytes(value);
      return F::held(s, Layer::setText(s, e, m.number, text.data(), text.size()));
    }
    const std::string json = Values::written(value, m.form);
    F::held(s, Layer::setJson(s, e, m.number, json.data(), json.size()));
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_ENTITYTYPE_HPP
