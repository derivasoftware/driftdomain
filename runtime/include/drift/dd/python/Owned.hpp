#ifndef DRIFTDOMAIN_DD_PYTHON_OWNED_HPP
#define DRIFTDOMAIN_DD_PYTHON_OWNED_HPP

#include <Python.h>

#include <utility>

#include "drift/dd/python/Raised.hpp"

namespace drift {
namespace dd {
namespace python {

/// An owned reference to a Python object: released when it goes out of scope, handed over by release() (DS-1364, from
/// October's spike).
class Owned {
 public:
  Owned() = default;
  explicit Owned(PyObject* object) : object_(object) {}  // takes it
  Owned(Owned&& other) noexcept : object_(other.release()) {}
  Owned(const Owned&) = delete;
  ~Owned() { Py_XDECREF(object_); }

  /// What a call of the C API gave, a new reference; Raised when it gave none.
  static Owned of(PyObject* made) {
    if (!made) throw Raised();
    return Owned(made);
  }
  /// One more reference to an object someone else holds.
  static Owned sharing(PyObject* held) {
    Py_XINCREF(held);
    return Owned(held);
  }

  PyObject* get() const { return object_; }
  PyObject* release() { return std::exchange(object_, nullptr); }

 private:
  PyObject* object_ = nullptr;
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_OWNED_HPP
