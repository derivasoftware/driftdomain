#ifndef DRIFTDOMAIN_DD_PYTHON_ENTRY_HPP
#define DRIFTDOMAIN_DD_PYTHON_ENTRY_HPP

#include <Python.h>

#include <exception>
#include <new>
#include <utility>

#include "drift/dd/python/Owned.hpp"
#include "drift/dd/python/Raised.hpp"

namespace drift {
namespace dd {
namespace python {

/// Where Python enters: a slot's work done, no C++ exception leaving it. What is thrown is the Python exception left set.
class Entry {
 public:
  /// The object the work gives; nullptr when it failed.
  template <class Work>
  static PyObject* object(Work&& work) noexcept {
    PyObject* out = nullptr;
    return done([&] { out = std::forward<Work>(work)().release(); }) ? out : nullptr;
  }
  /// 0, or -1 when it failed.
  template <class Work>
  static int status(Work&& work) noexcept {
    return done(std::forward<Work>(work)) ? 0 : -1;
  }
  /// The number the work gives; -1 when it failed.
  template <class Work>
  static Py_ssize_t number(Work&& work) noexcept {
    Py_ssize_t out = -1;
    return done([&] { out = std::forward<Work>(work)(); }) ? out : -1;
  }

  /// A call that answers 0, or -1 with its exception set.
  static void held(int status) {
    if (status < 0) throw Raised();
  }
  [[noreturn]] static void raise(PyObject* type, const char* message) {
    PyErr_SetString(type, message);
    throw Raised();
  }

 private:
  template <class Work>
  static bool done(Work&& work) noexcept {
    try {
      work();
      return true;
    } catch (const Raised&) {
    } catch (const std::bad_alloc&) {
      PyErr_NoMemory();
    } catch (const std::exception& e) {
      PyErr_SetString(PyExc_RuntimeError, e.what());
    }
    return false;
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_ENTRY_HPP
