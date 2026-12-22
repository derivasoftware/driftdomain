#ifndef DRIFTDOMAIN_DD_PYTHON_VALUES_HPP
#define DRIFTDOMAIN_DD_PYTHON_VALUES_HPP

#include <Python.h>

#include <string>
#include <string_view>

#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/MemberSpec.hpp"
#include "drift/dd/python/Owned.hpp"

namespace drift {
namespace dd {
namespace python {

/// Values between Python and the JSON the C layer gives and takes a collection as. What Python reads is a copy no one can
/// change by mistake: a tuple, a frozenset or a read-only mapping; the field is changed by assigning it.
class Values {
 public:
  static Owned text(std::string_view text) {
    return Owned::of(PyUnicode_FromStringAndSize(text.data(), static_cast<Py_ssize_t>(text.size())));
  }
  /// The bytes of a str, or of a str enum's value, for as long as it lives.
  static std::string_view bytes(PyObject* text) {
    Py_ssize_t size = 0;
    const char* data = PyUnicode_AsUTF8AndSize(text, &size);
    if (!data) throw Raised();
    return {data, static_cast<std::size_t>(size)};
  }

  /// A collection as Python reads it; `words`, when given, gives each text of a list or a set its enum's member.
  static Owned read(std::string_view json, MemberSpec::Form form, PyObject* words) {
    const Owned written = text(json);
    const Owned value = Owned::of(PyObject_CallFunctionObjArgs(function("loads").get(), written.get(), nullptr));
    if (!PyList_Check(value.get())) return frozen(value.get());
    Owned members = Owned::of(PyTuple_New(PyList_Size(value.get())));
    for (Py_ssize_t i = 0; i < PyList_Size(value.get()); ++i) {
      PyObject* one = PyList_GetItem(value.get(), i);
      PyObject* word = words && PyUnicode_Check(one) ? PyDict_GetItemWithError(words, one) : nullptr;
      if (!word && PyErr_Occurred()) throw Raised();
      Entry::held(PyTuple_SetItem(members.get(), i, word ? Owned::sharing(word).release() : frozen(one).release()));
    }
    return form == MemberSpec::Form::Set ? Owned::of(PyFrozenSet_New(members.get())) : std::move(members);
  }

  /// A Python value as JSON: a set only where the field is one, as it has no order.
  static std::string written(PyObject* value, MemberSpec::Form form) {
    const bool set = form == MemberSpec::Form::Set && PyAnySet_Check(value);
    const Owned plain = set ? Owned::of(PySequence_List(value)) : thawed(value);
    const Owned arguments = Owned::of(PyTuple_Pack(1, plain.get())), options = Owned::of(PyDict_New());
    Entry::held(PyDict_SetItemString(options.get(), "allow_nan", Py_False));
    const Owned json = Owned::of(PyObject_Call(function("dumps").get(), arguments.get(), options.get()));
    return std::string(bytes(json.get()));
  }

 private:
  static Owned function(const char* name) {
    const Owned json = Owned::of(PyImport_ImportModule("json"));
    return Owned::of(PyObject_GetAttrString(json.get(), name));
  }

  static Owned frozen(PyObject* value) {
    if (PyList_Check(value)) {
      Owned out = Owned::of(PyTuple_New(PyList_Size(value)));
      for (Py_ssize_t i = 0; i < PyList_Size(value); ++i) Entry::held(PyTuple_SetItem(out.get(), i, frozen(PyList_GetItem(value, i)).release()));
      return out;
    }
    if (!PyDict_Check(value)) return Owned::sharing(value);
    const Owned out = Owned::of(PyDict_New());
    PyObject *key = nullptr, *held = nullptr;
    for (Py_ssize_t at = 0; PyDict_Next(value, &at, &key, &held);) Entry::held(PyDict_SetItem(out.get(), key, frozen(held).get()));
    return Owned::of(PyDictProxy_New(out.get()));
  }

  // what read() gave as json.dumps takes it: tuples as lists, read-only mappings as dicts, whose keys are texts
  static Owned thawed(PyObject* value, int depth = 0) {
    if (depth > kDeepest) Entry::raise(PyExc_RecursionError, "a value nested deeper than a document's");
    if (PyList_Check(value) || PyTuple_Check(value)) {
      Owned out = Owned::of(PyList_New(0));
      for (Py_ssize_t i = 0; i < PySequence_Size(value); ++i) {
        const Owned one = Owned::of(PySequence_GetItem(value, i));
        Entry::held(PyList_Append(out.get(), thawed(one.get(), depth + 1).get()));
      }
      return out;
    }
    if (!PyDict_Check(value) && Py_TYPE(value) != &PyDictProxy_Type) return Owned::sharing(value);
    const Owned items = Owned::of(PyMapping_Items(value));
    Owned out = Owned::of(PyDict_New());
    for (Py_ssize_t i = 0; i < PyList_Size(items.get()); ++i) {
      PyObject* item = PyList_GetItem(items.get(), i);
      PyObject* key = PyTuple_GetItem(item, 0);
      if (!PyUnicode_Check(key)) Entry::raise(PyExc_TypeError, "a mapping's keys are texts");
      Entry::held(PyDict_SetItem(out.get(), key, thawed(PyTuple_GetItem(item, 1), depth + 1).get()));
    }
    return out;
  }

  static constexpr int kDeepest = 100;  // a value that holds itself ends there
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_VALUES_HPP
