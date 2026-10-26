// driftdomain runtime (C API backend): the out-of-line part.
#include "driftdomain/capi.hpp"

namespace dd {

PyObject* raise(PyObject* validation_error, const char* title, PyObject* input, const Errors& errors) {
  Ref line_errors(PyList_New(0));
  for (const auto& e : errors.items) {
    Ref d(PyDict_New());
    Ref type(PyUnicode_FromString(e.type.c_str()));
    PyDict_SetItemString(d.get(), "type", type.get());
    Ref loc(PyList_New(0));
    std::string part;
    for (char c : e.loc + ".") {
      if (c == '.') {
        if (!part.empty()) {
          Ref p(PyUnicode_FromString(part.c_str()));
          PyList_Append(loc.get(), p.get());
        }
        part.clear();
      } else {
        part += c;
      }
    }
    Ref loc_tuple(PyList_AsTuple(loc.get()));
    PyDict_SetItemString(d.get(), "loc", loc_tuple.get());
    PyDict_SetItemString(d.get(), "input", input ? input : Py_None);
    if (e.type == "value_error") {
      Ref ctx(PyDict_New());
      Ref err(PyObject_CallFunction(PyExc_ValueError, "s", e.msg.c_str()));
      PyDict_SetItemString(ctx.get(), "error", err.get());
      PyDict_SetItemString(d.get(), "ctx", ctx.get());
    } else if (e.type == "enum") {
      Ref ctx(PyDict_New());
      Ref expected(PyUnicode_FromString(e.msg.c_str()));
      PyDict_SetItemString(ctx.get(), "expected", expected.get());
      PyDict_SetItemString(d.get(), "ctx", ctx.get());
    }
    PyList_Append(line_errors.get(), d.get());
  }
  Ref exc(PyObject_CallMethod(validation_error, "from_exception_data", "sO", title, line_errors.get()));
  if (exc) PyErr_SetObject(reinterpret_cast<PyObject*>(Py_TYPE(exc.get())), exc.get());
  return nullptr;
}

}  // namespace dd
