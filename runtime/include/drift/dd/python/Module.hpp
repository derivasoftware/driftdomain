#ifndef DRIFTDOMAIN_DD_PYTHON_MODULE_HPP
#define DRIFTDOMAIN_DD_PYTHON_MODULE_HPP

#include <Python.h>

#include <cstring>
#include <vector>

#include "drift/dd/python/EntityType.hpp"
#include "drift/dd/python/EnumSpec.hpp"
#include "drift/dd/python/Face.hpp"
#include "drift/dd/python/RefsType.hpp"
#include "drift/dd/python/StoreType.hpp"

namespace drift {
namespace dd {
namespace python {

/// A domain's Python module, over its C layer (DS-1364): Store, Entity, Finding, a class per kind and an enum per enum. Its
/// classes last as long as the process, so it is made once.
template <class Layer>
class Module {
  using F = Face<Layer>;

 public:
  static PyObject* init() noexcept {
    return Entry::object([] {
      if (F::store) Entry::raise(PyExc_ImportError, "the module is loaded once in a process");
      static PyModuleDef definition = {PyModuleDef_HEAD_INIT, Layer::kName, Layer::kDoc, -1, nullptr, nullptr, nullptr, nullptr, nullptr};
      Owned module = Owned::of(PyModule_Create(&definition));
      const std::vector<KindSpec>& kinds = Layer::kinds();
      static std::vector<std::vector<PyGetSetDef>> properties(kinds.size());
      F::kinds.reserve(kinds.size());
      add(module.get(), Layer::kEntity, F::entity = EntityType<Layer>::type());
      add(module.get(), Layer::kFinding, F::finding = StoreType<Layer>::finding());
      add(module.get(), Layer::kRefs, F::refs = RefsType<Layer>::type());
      for (std::size_t i = 0; i < kinds.size(); ++i) {
        F::kinds.push_back(EntityType<Layer>::type(kinds[i], properties[i]));
        add(module.get(), kinds[i].name, F::kinds.back());
      }
      for (const EnumSpec& e : Layer::enums()) enumerate(module.get(), e);
      add(module.get(), Layer::kStore, F::store = StoreType<Layer>::type());
      return module;
    });
  }

 private:
  // under the name after its module's
  static void add(PyObject* module, const char* name, PyTypeObject* type) {
    Entry::held(PyObject_SetAttrString(module, std::strrchr(name, '.') + 1, reinterpret_cast<PyObject*>(type)));
  }

  // enum.Enum(name, values, type=str): each member is the text of its value, and prints as it
  static void enumerate(PyObject* module, const EnumSpec& e) {
    const Owned values = Owned::of(PyList_New(0)), options = Owned::of(PyDict_New());
    for (const auto& [name, value] : e.values) Entry::held(PyList_Append(values.get(), Owned::of(Py_BuildValue("(ss)", name, value)).get()));
    PyObject* text = reinterpret_cast<PyObject*>(&PyUnicode_Type);
    Entry::held(PyDict_SetItemString(options.get(), "type", text));
    Entry::held(PyDict_SetItemString(options.get(), "module", Owned::of(PyUnicode_FromString(Layer::kName)).get()));
    const Owned library = Owned::of(PyImport_ImportModule("enum")), base = Owned::of(PyObject_GetAttrString(library.get(), "Enum"));
    const Owned arguments = Owned::of(Py_BuildValue("(sO)", e.name, values.get()));
    const Owned made = Owned::of(PyObject_Call(base.get(), arguments.get(), options.get()));
    for (const char* prints : {"__str__", "__format__"})
      Entry::held(PyObject_SetAttrString(made.get(), prints, Owned::of(PyObject_GetAttrString(text, prints)).get()));
    Owned byText = Owned::of(PyDict_New());
    for (const auto& [name, value] : e.values)
      Entry::held(PyDict_SetItemString(byText.get(), value, Owned::of(PyObject_CallFunction(made.get(), "s", value)).get()));
    F::words.push_back(byText.release());
    Entry::held(PyObject_SetAttrString(module, e.name, made.get()));
  }
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_MODULE_HPP
