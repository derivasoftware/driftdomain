#ifndef DRIFTDOMAIN_DD_PYTHON_VALUES_HPP
#define DRIFTDOMAIN_DD_PYTHON_VALUES_HPP

#include <Python.h>

#include <cstddef>
#include <string_view>
#include <utility>

#include "drift/dd/python/Entry.hpp"
#include "drift/dd/python/MemberSpec.hpp"
#include "drift/dd/python/Owned.hpp"
#include "drift/dd/store/Datum.hpp"

namespace drift {
namespace dd {
namespace python {

/// Values between Python and the C layer, whose `Value` says its type and holds its members (DS-1373). What Python reads
/// is what no one can change by mistake: a tuple, a frozenset or a read-only mapping; the field is changed by assigning it.
class Values {
  using Type = store::Datum::Type;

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

  /// A field's value as Python reads it; `words`, when given, gives its text, or each of a list or a set, its enum's member.
  template <class Value>
  static Owned read(const Value& value, MemberSpec::Form form, PyObject* words) {
    if (value.type != Type::List) return worded(value, words);
    Owned members = sequence(value, words);
    return form == MemberSpec::Form::Set ? Owned::of(PyFrozenSet_New(members.get())) : std::move(members);
  }

 private:
  template <class Value>
  static Owned one(const Value& value) {
    switch (value.type) {
      case Type::Bool: return Owned::of(PyBool_FromLong(value.as.truth));
      case Type::Int: return Owned::of(PyLong_FromLongLong(value.as.whole));
      case Type::Natural: return Owned::of(PyLong_FromUnsignedLongLong(value.as.natural));
      case Type::Float: return Owned::of(PyFloat_FromDouble(value.as.real));
      case Type::Text: return text({value.as.text, value.size});
      case Type::List: return sequence(value, nullptr);
      case Type::Map: {
        const Owned out = Owned::of(PyDict_New());
        for (std::size_t i = 0; i < value.size; ++i)
          Entry::held(PyDict_SetItem(out.get(), one(value.as.items[2 * i]).get(), one(value.as.items[2 * i + 1]).get()));
        return Owned::of(PyDictProxy_New(out.get()));
      }
      default: return Owned::sharing(Py_None);
    }
  }
  template <class Value>
  static Owned worded(const Value& value, PyObject* words) {
    Owned out = one(value);
    PyObject* word = words && value.type == Type::Text ? PyDict_GetItemWithError(words, out.get()) : nullptr;
    if (!word && PyErr_Occurred()) throw Raised();
    return word ? Owned::sharing(word) : std::move(out);
  }
  template <class Value>
  static Owned sequence(const Value& value, PyObject* words) {
    Owned out = Owned::of(PyTuple_New(static_cast<Py_ssize_t>(value.size)));
    for (std::size_t i = 0; i < value.size; ++i)
      Entry::held(PyTuple_SetItem(out.get(), static_cast<Py_ssize_t>(i), worded(value.as.items[i], words).release()));
    return out;
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_VALUES_HPP
