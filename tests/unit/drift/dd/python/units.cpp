// The runtime's unit tests as a module Python loads (DS-1364): gtest inside the interpreter, as an extension links no
// libpython and a program of its own would need one. launch.cpp starts it: main(arguments) is gtest's.
#include <Python.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

static PyObject* run(PyObject*, PyObject* arguments) {
  std::vector<std::string> kept;
  for (Py_ssize_t i = 0; i < PyList_Size(arguments); ++i) {
    Py_ssize_t size = 0;
    const char* text = PyUnicode_AsUTF8AndSize(PyList_GetItem(arguments, i), &size);
    if (!text) return nullptr;
    kept.emplace_back(text, static_cast<std::size_t>(size));
  }
  std::vector<char*> argv;
  for (std::string& a : kept) argv.push_back(a.data());
  int argc = static_cast<int>(argv.size());
  argv.push_back(nullptr);
  ::testing::InitGoogleTest(&argc, argv.data());
  return PyLong_FromLong(RUN_ALL_TESTS());
}

PyMODINIT_FUNC PyInit_python_units(void) {
  static PyMethodDef methods[] = {{"main", run, METH_O, "gtest's main"}, {nullptr, nullptr, 0, nullptr}};
  static PyModuleDef definition = {PyModuleDef_HEAD_INIT, "python_units", nullptr, -1, methods, nullptr, nullptr, nullptr, nullptr};
  return PyModule_Create(&definition);
}
