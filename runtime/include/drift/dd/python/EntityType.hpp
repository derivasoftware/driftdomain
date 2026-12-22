#ifndef DRIFTDOMAIN_DD_PYTHON_ENTITYTYPE_HPP
#define DRIFTDOMAIN_DD_PYTHON_ENTITYTYPE_HPP

#include <Python.h>

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/Face.hpp"
#include "drift/dd/python/Given.hpp"
#include "drift/dd/python/Kept.hpp"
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
    static PyMethodDef methods[] = {{"__reduce__", reduce, METH_NOARGS, "What pickle and copy make it again of."}, {nullptr, nullptr, 0, nullptr}};
    PyType_Slot slots[] = {{Py_tp_doc, const_cast<char*>("An entity of a store. It is a reference: what it reads and writes is the store's.")},
                           {Py_tp_new, reinterpret_cast<void*>(create)},
                           {Py_tp_dealloc, reinterpret_cast<void*>(dealloc)},
                           {Py_tp_getset, own},
                           {Py_tp_methods, methods},
                           {Py_tp_str, reinterpret_cast<void*>(str)},
                           {Py_tp_repr, reinterpret_cast<void*>(repr)},
                           {Py_tp_richcompare, reinterpret_cast<void*>(compare)},
                           {Py_tp_hash, reinterpret_cast<void*>(hash)},
                           {0, nullptr}};
    PyType_Spec spec = {Layer::kEntity, sizeof(EntityObject), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE, slots};
    PyObject* made = Owned::of(PyType_FromSpec(&spec)).release();
    return reinterpret_cast<PyTypeObject*>(made);
  }

  /// The module's function a pickle calls: _entity(class, store, number), the entity of the store with that number.
  static PyObject* named(PyObject* module, PyObject* arguments) {
    static_cast<void>(module);
    return Entry::object([&] {
      PyObject *type = nullptr, *in = nullptr;
      unsigned number = 0;
      if (!PyArg_ParseTuple(arguments, "OOI:_entity", &type, &in, &number)) throw Raised();
      if (!PyObject_TypeCheck(in, F::store)) Entry::raise(PyExc_TypeError, "an entity is of a Store");
      int kind = 0;
      F::held(F::storeOf(in), Layer::kindOf(F::storeOf(in), number, &kind));
      if (F::kindOf(type) != kind) Entry::raise(PyExc_TypeError, "the entity is of another kind");
      return F::of(reinterpret_cast<PyTypeObject*>(type), kind, in, number);
    });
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
      Owned self = F::of(type, kind, in, 0);
      // a program's own class may have members of its own, or its own way to write one: each is assigned
      const bool own = type != F::kinds[static_cast<std::size_t>(kind - 1)];
      Given given;
      std::vector<std::int32_t> fields;
      std::vector<store::Datum> values;
      std::vector<std::pair<const MemberSpec*, PyObject*>> refs;
      PyObject *key = nullptr, *value = nullptr;
      for (Py_ssize_t at = 0; members && !own && PyDict_Next(members, &at, &key, &value);) {
        const MemberSpec& m = member(kind, key);
        if (m.form == Form::One || m.form == Form::Many) {
          if (value != Py_None || m.form == Form::Many) refs.emplace_back(&m, value);
        } else if (value != Py_None || m.defaulted) {
          fields.push_back(m.number);
          values.push_back(given.of(value, m.form));
        }
      }
      const std::string_view name = Values::bytes(named);
      auto* s = F::storeOf(in);
      std::uint32_t number = 0;
      F::held(s, Layer::createWith(s, kind, name.data(), name.size(), fields.data(),
                                     reinterpret_cast<const typename Layer::Value*>(values.data()), fields.size(), &number));
      F::entityOf(self.get())->entity = number;
      try {
        for (const auto& [m, targets] : refs) {
          if (m->form == Form::One) RefsType<Layer>::add(self.get(), m->number, targets);
          else RefsType<Layer>::first(self.get(), m->number, targets);
        }
        for (Py_ssize_t at = 0; members && own && PyDict_Next(members, &at, &key, &value);)
          if (PyObject_SetAttr(self.get(), key, value) < 0) {
            if (PyErr_ExceptionMatches(PyExc_AttributeError)) none(kind, key);
            throw Raised();
          }
      } catch (const Raised&) {
        PyObject *what = nullptr, *why = nullptr, *where = nullptr;
        PyErr_Fetch(&what, &why, &where);
        Layer::destroy(s, number);  // none of it is made
        PyErr_Restore(what, why, where);
        throw;
      }
      return self;
    });
  }
  // the member a new entity is given a value for
  static const MemberSpec& member(int kind, PyObject* key) {
    const auto& all = F::members[static_cast<std::size_t>(kind - 1)];
    const auto found = all.find(Values::bytes(key));
    if (found == all.end() || found->second->form == Form::Inverse) none(kind, key);
    return *found->second;
  }
  [[noreturn]] static void none(int kind, PyObject* key) {
    PyErr_Format(PyExc_TypeError, "%s has no member %U to give a value", Layer::kinds()[static_cast<std::size_t>(kind - 1)].name, key);
    throw Raised();
  }

  // what pickle and copy make it again of: its class, its store and its number, and what a program's own class keeps on it
  static PyObject* reduce(PyObject* self, PyObject* unused) {
    static_cast<void>(unused);
    return Entry::object([&] {
      PyObject* type = reinterpret_cast<PyObject*>(Py_TYPE(self));
      int kind = 0;
      F::held(F::layerOf(self), Layer::kindOf(F::layerOf(self), F::entityOf(self)->entity, &kind));
      const Owned of = Owned::of(Py_BuildValue("(OOI)", type, F::entityOf(self)->store, static_cast<unsigned>(F::entityOf(self)->entity)));
      const PyTypeObject* plain = kind ? F::kinds[static_cast<std::size_t>(kind - 1)] : F::entity;
      const Owned kept(Py_TYPE(self) == plain ? nullptr : PyObject_GetAttrString(self, "__dict__"));
      PyErr_Clear();  // a class with __slots__ has none
      return Owned::of(kept.get() ? PyTuple_Pack(3, F::named, of.get(), kept.get()) : PyTuple_Pack(2, F::named, of.get()));
    });
  }

  static void dealloc(PyObject* self) {
    Kept::free(*F::entityOf(self));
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
    return kept(self, Kept::kName, [&] { return nameOf(self); });
  }
  static PyObject* str(PyObject* self) { return name(self, nullptr); }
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
    const MemberSpec& m = *static_cast<const MemberSpec*>(closure);
    return kept(self, m.slot, [&] { return read(self, m); });
  }
  // what the object keeps of a member, else what `give` reads of it, kept from then on
  template <class Give>
  static PyObject* kept(PyObject* self, int slot, Give give) {
    const std::uint64_t writes = F::writesOf(self);
    if (PyObject* again = Kept::again(*F::entityOf(self), writes, slot)) return again;
    return Entry::object([&] { return Kept::keep(*F::entityOf(self), writes, slot, give()); });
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
    switch (m.form) {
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
        typename Layer::Value value{};
        if (!F::present(s, Layer::get(s, e, m.number, &value))) return Owned::sharing(Py_None);
        return Values::read(value, m.form, m.words < 0 ? nullptr : F::words[static_cast<std::size_t>(m.words)]);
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
    Given given;
    const store::Datum taken = given.of(value, m.form);
    F::held(s, Layer::set(s, e, m.number, reinterpret_cast<const typename Layer::Value*>(&taken)));
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_ENTITYTYPE_HPP
