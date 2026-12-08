// driftdomain runtime for the CPython C API backend: what every generated module shares.
// No binding library: the generator writes the C API calls, this header gives them a floor.
#ifndef DRIFTDOMAIN_CAPI_HPP
#define DRIFTDOMAIN_CAPI_HPP

// PY_SSIZE_T_CLEAN, which must come before Python.h, is the build's: cmake/driftdomain.cmake defines it on
// every module of this backend, so the header declares no macro of its own.
#include <Python.h>

#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "driftdomain/field_error.hpp"

namespace dd {

/// An owned reference: released when it goes out of scope, handed over with release().
class Ref {
 public:
  Ref() = default;
  explicit Ref(PyObject* p) : p_(p) {}  // steals
  Ref(const Ref&) = delete;
  Ref& operator=(const Ref&) = delete;
  Ref(Ref&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
  Ref& operator=(Ref&& o) noexcept {
    if (this != &o) {
      Py_XDECREF(p_);
      p_ = o.p_;
      o.p_ = nullptr;
    }
    return *this;
  }
  ~Ref() { Py_XDECREF(p_); }
  PyObject* get() const { return p_; }
  PyObject* release() {
    PyObject* p = p_;
    p_ = nullptr;
    return p;
  }
  explicit operator bool() const { return p_ != nullptr; }

 private:
  PyObject* p_ = nullptr;
};

// ---- the object: [PyObject_HEAD][value*][slot per field and property][the C++ value] ----
struct Object {
  PyObject_HEAD void* value;
};
inline PyObject** slots(PyObject* self) { return reinterpret_cast<PyObject**>(reinterpret_cast<char*>(self) + sizeof(Object)); }
template <class T>
T& value(PyObject* self) {
  return *static_cast<T*>(reinterpret_cast<Object*>(self)->value);
}
/// The size of an object of a type with `nslots` slots and a value of type T, and where the value sits.
template <class T>
constexpr std::size_t value_offset(std::size_t nslots) {
  const std::size_t raw = sizeof(Object) + nslots * sizeof(PyObject*);
  return (raw + alignof(T) - 1) / alignof(T) * alignof(T);
}
template <class T>
constexpr std::size_t basic_size(std::size_t nslots) {
  return value_offset<T>(nslots) + sizeof(T);
}

// ---- Pydantic's errors ----
struct Errors {
  std::vector<FieldError> items;
  bool empty() const { return items.empty(); }
  void add(std::string loc, const char* type, std::string msg = "") { items.push_back({std::move(loc), type, std::move(msg)}); }
  void add_all(const std::vector<FieldError>& more, const std::string& prefix) {
    for (const auto& e : more) items.push_back({prefix + e.loc, e.type, e.msg});
  }
};

/// Sets pydantic_core.ValidationError with every error; always returns nullptr for the caller to return.
PyObject* raise(PyObject* validation_error, const char* title, PyObject* input, const Errors& errors);

// ---- Pydantic's lax mode ----
inline bool as_str(PyObject* v, std::string& out) {
  if (!PyUnicode_Check(v)) return false;  // a str Enum member is a str whose text is its value
  Py_ssize_t n = 0;
  const char* s = PyUnicode_AsUTF8AndSize(v, &n);
  if (!s) {
    PyErr_Clear();
    return false;
  }
  out.assign(s, static_cast<std::size_t>(n));
  return true;
}
inline bool as_int(PyObject* v, int64_t& out) {
  if (PyLong_Check(v)) {  // bool is an int too, as in Pydantic's lax mode
    int overflow = 0;
    const long long x = PyLong_AsLongLongAndOverflow(v, &overflow);
    if (overflow || (x == -1 && PyErr_Occurred())) {
      PyErr_Clear();
      return false;
    }
    out = x;
    return true;
  }
  std::string s;
  if (as_str(v, s) && !s.empty() && s.find_first_not_of("+-0123456789") == std::string::npos) {
    out = std::stoll(s);
    return true;
  }
  return false;
}
inline bool as_float(PyObject* v, double& out) {
  if (PyFloat_Check(v) || PyLong_Check(v)) {
    out = PyFloat_AsDouble(v);
    if (out == -1.0 && PyErr_Occurred()) {
      PyErr_Clear();
      return false;
    }
    return true;
  }
  return false;
}
inline bool as_bool(PyObject* v, bool& out) {
  if (PyBool_Check(v)) {
    out = v == Py_True;
    return true;
  }
  int64_t i = 0;
  if (PyLong_Check(v) && as_int(v, i) && (i == 0 || i == 1)) {
    out = i == 1;
    return true;
  }
  std::string s;
  if (as_str(v, s)) {
    if (s == "true" || s == "True" || s == "1" || s == "yes" || s == "on") return out = true, true;
    if (s == "false" || s == "False" || s == "0" || s == "no" || s == "off") return out = false, true;
  }
  return false;
}
inline bool is_iterable(PyObject* v) { return !PyUnicode_Check(v) && Py_TYPE(v)->tp_iter != nullptr; }

/// A field read from a dict (borrowed or nullptr), or from an object's attribute (owned, in `holder`).
inline PyObject* field_of(PyObject* in, bool mapping, PyObject* name, Ref& holder) {
  if (mapping) {
    PyObject* v = PyDict_GetItemWithError(in, name);
    if (!v) PyErr_Clear();
    return v;
  }
  holder = Ref(PyObject_GetAttr(in, name));
  if (!holder) PyErr_Clear();
  return holder.get();
}

// ---- C++ to Python ----
inline PyObject* py(const std::string& s) { return PyUnicode_FromStringAndSize(s.data(), static_cast<Py_ssize_t>(s.size())); }
inline PyObject* py(int64_t i) { return PyLong_FromLongLong(i); }
inline PyObject* py(double d) { return PyFloat_FromDouble(d); }
inline PyObject* py_bool(bool b) { return Py_NewRef(b ? Py_True : Py_False); }

inline void hash_mix(std::size_t& h, std::size_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); }

}  // namespace dd

#endif  // DRIFTDOMAIN_CAPI_HPP
