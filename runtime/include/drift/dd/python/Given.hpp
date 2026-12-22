#ifndef DRIFTDOMAIN_DD_PYTHON_GIVEN_HPP
#define DRIFTDOMAIN_DD_PYTHON_GIVEN_HPP

#include <Python.h>

#include <cstddef>
#include <string_view>
#include <vector>

#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/MemberSpec.hpp"
#include "drift/dd/python/Owned.hpp"
#include "drift/dd/python/Values.hpp"
#include "drift/dd/store/Datum.hpp"
#include "drift/dd/store/Room.hpp"

namespace drift {
namespace dd {
namespace python {

/// Python's values as the C layer takes them, their texts Python's own: good while both this and what was given live (DS-1373).
class Given {
  using Value = store::Datum;
  using Type = Value::Type;

 public:
  /// A set only where the field is one, as it has no order.
  Value of(PyObject* value, MemberSpec::Form form) {
    if (form != MemberSpec::Form::Set || !PyAnySet_Check(value)) return of(value, 0);
    held_.push_back(Owned::of(PySequence_List(value)));
    return of(held_.back().get(), 0);
  }
  /// A document: what json would write of it.
  Value document(PyObject* value) { return of(value, 1); }

 private:
  static constexpr int kDeepest = 100;  // a value that holds itself ends there

  Value of(PyObject* value, int depth) {
    if (depth > kDeepest) Entry::raise(PyExc_RecursionError, "a value nested deeper than a document's");
    Value out{};
    if (PyUnicode_Check(value)) text(value, out);
    else if (value == Py_None) out.type = Type::None;
    else if (PyBool_Check(value)) out.type = Type::Bool, out.as.truth = value == Py_True;
    else if (PyLong_Check(value)) whole(value, depth, out);
    else if (PyFloat_Check(value)) out.type = Type::Float, out.as.real = PyFloat_AsDouble(value);
    else if (PyList_Check(value)) list(value, PyList_Size(value), PyList_GetItem, depth, out);
    else if (PyTuple_Check(value)) list(value, PyTuple_Size(value), PyTuple_GetItem, depth, out);
    else if (PyDict_Check(value)) map(value, depth, out);
    else if (Py_TYPE(value) == &PyDictProxy_Type) {
      held_.push_back(Owned::of(PyDict_New()));
      PyObject* plain = held_.back().get();
      Entry::held(PyDict_Update(plain, value));
      map(plain, depth, out);
    } else {
      const Owned type = Owned::of(PyObject_GetAttrString(reinterpret_cast<PyObject*>(Py_TYPE(value)), "__name__"));
      PyErr_Format(PyExc_TypeError, "no value of a domain is a %U", type.get());
      throw Raised();
    }
    return out;
  }

  static void text(PyObject* value, Value& out) {
    const std::string_view held = Values::bytes(value);
    out.type = Type::Text;
    out.size = held.size();
    out.as.text = held.data();
  }
  static void whole(PyObject* value, int depth, Value& out) {
    int past = 0;
    const long long number = PyLong_AsLongLongAndOverflow(value, &past);
    if (number == -1 && PyErr_Occurred()) throw Raised();
    out.type = Type::Int;
    out.as.whole = number;
    if (past == 0) return;
    if (past < 0 || depth == 0) Entry::raise(PyExc_OverflowError, "an int of more than 64 bits");
    out.type = Type::Natural;  // in a record, as its JSON
    out.as.natural = PyLong_AsUnsignedLongLong(value);
    if (PyErr_Occurred()) throw Raised();
  }
  template <class At>
  void list(PyObject* value, Py_ssize_t size, At at, int depth, Value& out) {
    Value* items = room_.take(static_cast<std::size_t>(size));
    out.type = Type::List;
    out.size = static_cast<std::size_t>(size);
    out.as.items = items;
    for (Py_ssize_t i = 0; i < size; ++i) items[i] = of(at(value, i), depth + 1);
  }
  void map(PyObject* value, int depth, Value& out) {
    const auto size = static_cast<std::size_t>(PyDict_Size(value));
    Value* items = room_.take(2 * size);
    out.type = Type::Map;
    out.size = size;
    out.as.items = items;
    PyObject *key = nullptr, *one = nullptr;
    for (Py_ssize_t at = 0; PyDict_Next(value, &at, &key, &one);) {
      if (!PyUnicode_Check(key)) Entry::raise(PyExc_TypeError, "a mapping's keys are texts");
      text(key, *items++);
      *items++ = of(one, depth + 1);
    }
  }

  store::Room room_;
  std::vector<Owned> held_;  // what was made on the way
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_GIVEN_HPP
