#ifndef DRIFTDOMAIN_DD_PYTHON_STORETYPE_HPP
#define DRIFTDOMAIN_DD_PYTHON_STORETYPE_HPP

#include <Python.h>

#include <cstdint>
#include <string_view>

#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/Face.hpp"
#include "drift/dd/python/Given.hpp"
#include "drift/dd/python/Values.hpp"

namespace drift {
namespace dd {
namespace python {

/// Store: the entities of a domain, theirs until the last object that names one of them goes.
template <class Layer>
class StoreType {
  using F = Face<Layer>;
  using Store = typename Layer::Store;

 public:
  static PyTypeObject* type() {
    static PyMethodDef methods[] = {
        {"load", load, METH_O, "Adds every instance of a dd-ir/0 document, a str, bytes or a dict: all of them, or none when it is refused."},
        {"find", find, METH_VARARGS, "find(kind, name): the entity of the class, or of one derived from it, with that name; None for none."},
        {"entities", entities, METH_VARARGS, "entities(kind=Entity): those of the class or of one derived from it, in the order made, as a list."},
        {"delete", remove, METH_O, "Deletes the entity: each object that names it is refused from then on."},
        {"check", check, METH_NOARGS, "Runs the domain's checks over what the store holds now: a list of Finding, in dd check's order, which stays as it is whatever is written after."},
        {"findings_json", findingsJson, METH_NOARGS, "The findings of what the store holds now as the document dd check writes: checked first when nobody has, or something was written since."},
        {"__copy__", copy, METH_NOARGS, "Another store with the same entities."},
        {"__deepcopy__", copy, METH_O, "Another store with the same entities."},
        {"__reduce__", reduce, METH_NOARGS, "A store and the image it is restored from."},
        {"__setstate__", restore, METH_O, "The entities of the store an image was made of, in this one, which holds none."},
        {nullptr, nullptr, 0, nullptr}};
    PyType_Slot slots[] = {{Py_tp_doc, const_cast<char*>("The entities of the domain, held and checked in C++.")},
                           {Py_tp_new, reinterpret_cast<void*>(create)},
                           {Py_tp_dealloc, reinterpret_cast<void*>(dealloc)},
                           {Py_tp_methods, methods},
                           {0, nullptr}};
    PyType_Spec spec = {Layer::kStore, sizeof(StoreObject<typename Layer::Store>), 0, Py_TPFLAGS_DEFAULT, slots};
    PyObject* made = Owned::of(PyType_FromSpec(&spec)).release();
    return reinterpret_cast<PyTypeObject*>(made);
  }

  static PyTypeObject* finding() {
    static PyStructSequence_Field fields[] = {{"code", nullptr},
                                              {"severity", nullptr},
                                              {"message", nullptr},
                                              {"entity", "the entity it is about; None for none"},
                                              {"subject", "its name with its domain"},
                                              {"file", "where it is written; None when it was made here"},
                                              {"line", nullptr},
                                              {"fails", "whether its severity fails the check"},
                                              {"apart", "whether its severity is kept apart, as coverage"},
                                              {nullptr, nullptr}};
    static PyStructSequence_Desc description = {Layer::kFinding, "What a check found.", fields, 9};
    PyTypeObject* made = PyStructSequence_NewType(&description);
    if (!made) throw Raised();
    return made;
  }

 private:
  static PyObject* create(PyTypeObject* type, PyObject* arguments, PyObject* names) {
    return Entry::object([&] {
      if (PyTuple_Size(arguments) || (names && PyDict_Size(names))) Entry::raise(PyExc_TypeError, "Store takes no arguments");
      return holding(type, Layer::open());
    });
  }
  // the object of a store just made, which it closes
  static Owned holding(PyTypeObject* type, Store* made) {
    if (!made) throw std::bad_alloc();
    Owned self(PyType_GenericAlloc(type, 0));
    if (!self.get()) {
      Layer::close(made);
      throw Raised();
    }
    auto* object = reinterpret_cast<StoreObject<typename Layer::Store>*>(self.get());
    object->store = made;
    object->writes = Layer::writes(made);
    return self;
  }
  static PyObject* copy(PyObject* self, PyObject* memo) {
    static_cast<void>(memo);
    return Entry::object([&] { return holding(Py_TYPE(self), Layer::copy(F::storeOf(self))); });
  }
  static PyObject* reduce(PyObject* self, PyObject* none) {
    static_cast<void>(none);
    return Entry::object([&] {
      typename Layer::Text image{};
      F::held(F::storeOf(self), Layer::save(F::storeOf(self), &image));
      return Owned::of(Py_BuildValue("(O()y#)", Py_TYPE(self), image.data, static_cast<Py_ssize_t>(image.size)));
    });
  }
  static PyObject* restore(PyObject* self, PyObject* image) {
    return Entry::object([&] {
      if (!PyBytes_Check(image)) Entry::raise(PyExc_TypeError, "an image of a store is bytes");
      F::held(F::storeOf(self), Layer::restore(F::storeOf(self), PyBytes_AsString(image), static_cast<std::size_t>(PyBytes_Size(image))));
      return Owned::sharing(Py_None);
    });
  }
  static void dealloc(PyObject* self) {
    Layer::close(F::storeOf(self));
    F::freed(self);
  }

  static PyObject* load(PyObject* self, PyObject* document) {
    return Entry::object([&] {
      if (PyDict_Check(document)) {
        Given given;
        const store::Datum value = given.document(document);
        F::held(F::storeOf(self), Layer::loadValue(F::storeOf(self), reinterpret_cast<const typename Layer::Value*>(&value)));
        return Owned::sharing(Py_None);
      }
      std::string_view json;
      if (PyBytes_Check(document)) json = {PyBytes_AsString(document), static_cast<std::size_t>(PyBytes_Size(document))};
      else if (PyUnicode_Check(document)) json = Values::bytes(document);
      else Entry::raise(PyExc_TypeError, "a document is a str, bytes or a dict");
      F::held(F::storeOf(self), Layer::load(F::storeOf(self), json.data(), json.size()));
      return Owned::sharing(Py_None);
    });
  }
  static PyObject* find(PyObject* self, PyObject* arguments) {
    return Entry::object([&] {
      PyObject *kind = nullptr, *name = nullptr;
      if (!PyArg_ParseTuple(arguments, "OU:find", &kind, &name)) throw Raised();
      const int number = F::kindOf(kind);
      if (number == 0) Entry::raise(PyExc_TypeError, "an entity is found by its kind's class");
      const std::string_view text = Values::bytes(name);
      std::uint32_t found = 0;
      F::held(F::storeOf(self), Layer::find(F::storeOf(self), number, text.data(), text.size(), &found));
      return found ? F::wrapped(self, found) : Owned::sharing(Py_None);
    });
  }
  static PyObject* entities(PyObject* self, PyObject* arguments) {
    return Entry::object([&] {
      PyObject* kind = reinterpret_cast<PyObject*>(F::entity);
      if (!PyArg_ParseTuple(arguments, "|O:entities", &kind)) throw Raised();
      const int number = F::kindOf(kind);
      Owned out = Owned::of(PyList_New(0));
      for (std::uint32_t at = 0;;) {
        F::held(F::storeOf(self), Layer::next(F::storeOf(self), number, at, &at));
        if (at == 0) return out;
        Entry::held(PyList_Append(out.get(), F::wrapped(self, at).get()));
      }
    });
  }
  static PyObject* remove(PyObject* self, PyObject* entity) {
    return Entry::object([&] {
      if (!F::isEntity(entity)) Entry::raise(PyExc_TypeError, "delete takes an entity");
      if (F::entityOf(entity)->store != self) Entry::raise(PyExc_ValueError, "the entity is of another store");
      F::held(F::storeOf(self), Layer::destroy(F::storeOf(self), F::entityOf(entity)->entity));
      return Owned::sharing(Py_None);
    });
  }

  static PyObject* check(PyObject* self, PyObject* none) {
    static_cast<void>(none);
    return Entry::object([&] {
      auto* s = F::storeOf(self);
      std::size_t count = 0;
      F::held(s, Layer::check(s, &count));
      Owned out = Owned::of(PyList_New(0));
      for (std::size_t i = 0; i < count; ++i) {
        typename Layer::Finding f{};
        F::held(s, Layer::findingAt(s, i, &f));
        const Owned one = Owned::of(PyStructSequence_New(F::finding));
        Py_ssize_t at = 0;
        const auto put = [&](Owned value) { PyStructSequence_SetItem(one.get(), at++, value.release()); };
        const auto text = [](const typename Layer::Text& t) { return Values::text({t.data, t.size}); };
        put(text(f.code));
        put(text(f.severity));
        put(text(f.message));
        put(f.entity ? F::wrapped(self, f.entity) : Owned::sharing(Py_None));
        put(text(f.subject));
        put(f.located ? text(f.file) : Owned::sharing(Py_None));
        put(f.located ? Owned::of(PyLong_FromLongLong(f.line)) : Owned::sharing(Py_None));
        put(Owned::of(PyBool_FromLong(f.fails)));
        put(Owned::of(PyBool_FromLong(f.apart)));
        Entry::held(PyList_Append(out.get(), one.get()));
      }
      return out;
    });
  }
  static PyObject* findingsJson(PyObject* self, PyObject* none) {
    static_cast<void>(none);
    return Entry::object([&] {
      typename Layer::Text json{};
      F::held(F::storeOf(self), Layer::findingsJson(F::storeOf(self), &json));
      return Values::text({json.data, json.size});
    });
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_STORETYPE_HPP
