"""The CPython C API backend: one module.cpp per domain, no binding library.

Object layout: [PyObject_HEAD][value*][one slot per field and property][the C++ value].
A field's Python value is built on its first read and kept in its slot (the model is frozen);
a base's slots come first, so a subclass keeps its base's indices.
"""
from __future__ import annotations

from driftdomain.cpp import CppModel, member
from driftdomain.domain import Dataclass, Domain, Field, Type


class CApi:
    def __init__(self, domain: Domain, model: CppModel, module: str, enums: dict[str, str], properties: dict[str, list[str]],
                 computed: dict[str, list[str]] | None = None, functions: dict[str, dict] | None = None):
        self.computed = computed or {}
        self.module_functions = functions or {}
        self.d = domain
        self.m = model
        self.ns = model.ns
        self.module = module
        self.enums = enums
        self.properties = properties
        self.n = 0
        self.names: set[str] = set()

    def tmp(self) -> str:
        self.n += 1
        return f"t{self.n}"

    def is_enum(self, t: Type) -> bool:
        return t.name in self.m.enum_names

    def is_class(self, t: Type) -> bool:
        return self.d.by_name(t.name) is not None

    def lineage(self, c: Dataclass) -> list[Dataclass]:
        base = self.d.by_name(c.base) if c.base else None
        return (self.lineage(base) if base else []) + [c]

    def props(self, c: Dataclass) -> list:
        return [m for m in c.methods if m.name in self.properties.get(c.name, [])]

    def slots(self, c: Dataclass) -> list[tuple[Dataclass, str, object]]:
        """Every slot of the class: per class of its lineage, its fields then its properties."""
        out = []
        for k in self.lineage(c):
            out += [(k, "field", f) for f in self.d.own_fields(k)]
            out += [(k, "property", m) for m in self.props(k)]
        return out

    def index(self, c: Dataclass, name: str) -> int:
        return next(i for i, (_, _, x) in enumerate(self.slots(c)) if x.name == name)

    def key(self, name: str) -> str:
        self.names.add(name)
        return f"g_name_{name.lstrip('_')}_{len(name) - len(name.lstrip('_'))}"

    # ---- Python -> C++ ----
    def read(self, t: Type, src: str, dst: str, key: str, ind: str) -> list[str]:
        scalar = {"str": ("as_str", "string_type"), "int": ("as_int", "int_type"), "bool": ("as_bool", "bool_parsing"),
                  "float": ("as_float", "float_type")}
        if t.name in scalar:
            fn, err = scalar[t.name]
            return [f'{ind}if (!dd::{fn}({src}, {dst})) e.add({key}, "{err}");']
        if self.is_enum(t):
            values = " or ".join(f"'{v}'" for v in next(x for x in self.d.enums if x.name == t.name).values)
            s, x = self.tmp(), self.tmp()
            return [f"{ind}{{",
                    f"{ind}  std::string {s};",
                    f"{ind}  auto {x} = dd::as_str({src}, {s}) ? {self.ns}::{t.name}_from({s}) : std::nullopt;",
                    f"{ind}  if ({x}) {dst} = *{x};",
                    f'{ind}  else e.add({key}, "enum", "{values}");',
                    f"{ind}}}"]
        if self.is_class(t):
            return [f'{ind}read_{t.name}({src}, {dst}, e, {key} + ".");']
        if t.name == "optional":
            v = self.tmp()
            return [f"{ind}if ({src} == Py_None) {dst}.reset();",
                    f"{ind}else {{",
                    f"{ind}  {self.m.ctype(t.args[0], True)} {v}{{}};",
                    *self.read(t.args[0], src, v, key, ind + "  "),
                    f"{ind}  {dst} = std::move({v});",
                    f"{ind}}}"]
        if t.name in ("list", "tuple", "frozenset", "set"):
            it, raw, item, v = self.tmp(), self.tmp(), self.tmp(), self.tmp()
            add = "push_back" if t.name in ("list", "tuple") else "insert"
            err = {"list": "list_type", "tuple": "tuple_type", "frozenset": "frozen_set_type", "set": "set_type"}[t.name]
            return [f'{ind}if (!dd::is_iterable({src})) e.add({key}, "{err}");',
                    f"{ind}else {{",
                    f"{ind}  {dst}.clear();",
                    f"{ind}  dd::Ref {it}(PyObject_GetIter({src}));",
                    f"{ind}  if ({it}) {{",
                    f"{ind}    while (PyObject* {raw} = PyIter_Next({it}.get())) {{",
                    f"{ind}      dd::Ref {item}({raw});",
                    f"{ind}      {self.m.ctype(t.args[0], True)} {v}{{}};",
                    *self.read(t.args[0], f"{item}.get()", v, key, ind + "      "),
                    f"{ind}      {dst}.{add}(std::move({v}));",
                    f"{ind}    }}",
                    f"{ind}  }}",
                    f"{ind}  PyErr_Clear();",
                    f"{ind}}}"]
        if t.name == "dict":
            pos, k, val, kv, vv = self.tmp(), self.tmp(), self.tmp(), self.tmp(), self.tmp()
            return [f'{ind}if (!PyDict_Check({src})) e.add({key}, "dict_type");',
                    f"{ind}else {{",
                    f"{ind}  Py_ssize_t {pos} = 0;",
                    f"{ind}  PyObject *{k}, *{val};",
                    f"{ind}  while (PyDict_Next({src}, &{pos}, &{k}, &{val})) {{",
                    f"{ind}    {self.m.ctype(t.args[0], True)} {kv}{{}};",
                    *self.read(t.args[0], k, kv, key, ind + "    "),
                    f"{ind}    {self.m.ctype(t.args[1], True)} {vv}{{}};",
                    *self.read(t.args[1], val, vv, key, ind + "    "),
                    f"{ind}    {dst}[{kv}] = std::move({vv});",
                    f"{ind}  }}",
                    f"{ind}}}"]
        raise ValueError(f"driftdomain cannot read type {t}")

    # ---- C++ -> Python: a new reference (mode: attr | python | json) ----
    def py(self, t: Type, expr: str, mode: str) -> str:
        if t.name == "str":
            return f"dd::py({expr})"
        if t.name == "int":
            return f"dd::py(static_cast<int64_t>({expr}))"
        if t.name == "float":
            return f"dd::py(static_cast<double>({expr}))"
        if t.name == "bool":
            return f"dd::py_bool({expr})"
        if self.is_enum(t):
            if mode == "json":
                return f"PyUnicode_FromString({self.ns}::name({expr}))"
            return f"Py_NewRef(g_enum_{t.name}[static_cast<int>({expr})])"
        if self.is_class(t):
            if mode == "attr":
                return f"new_{t.name}(g_type_{t.name}, {self.ns}::{t.name}({expr}))"
            return f"dump_{t.name}({expr}, {'true' if mode == 'json' else 'false'})"
        if t.name == "optional":
            return f"(({expr}) ? {self.py(t.args[0], '*(' + expr + ')', mode)} : Py_NewRef(Py_None))"
        if t.name in ("list", "tuple", "frozenset", "set"):
            x, l, i = self.tmp(), self.tmp(), self.tmp()
            inner = self.py(t.args[0], x, mode)
            as_tuple = t.name == "tuple" and mode != "json"
            if as_tuple:
                body = (f"PyObject* {l} = PyTuple_New(static_cast<Py_ssize_t>(({expr}).size())); Py_ssize_t {i} = 0; "
                        f"for (const auto& {x} : {expr}) PyTuple_SET_ITEM({l}, {i}++, {inner}); return {l};")
            else:
                body = (f"PyObject* {l} = PyList_New(static_cast<Py_ssize_t>(({expr}).size())); Py_ssize_t {i} = 0; "
                        f"for (const auto& {x} : {expr}) PyList_SET_ITEM({l}, {i}++, {inner});")
                if mode != "json" and t.name in ("frozenset", "set"):
                    maker = "PyFrozenSet_New" if t.name == "frozenset" else "PySet_New"
                    body += f" PyObject* s = {maker}({l}); Py_DECREF({l}); return s;"
                else:
                    body += f" return {l};"
            return f"[&]() -> PyObject* {{ {body} }}()"
        raise ValueError(f"driftdomain cannot write type {t}")

    def hash_lines(self, t: Type, expr: str, ind: str) -> list[str]:
        if t.name == "str":
            return [f"{ind}dd::hash_mix(h, std::hash<std::string>{{}}({expr}));"]
        if t.name in ("int", "bool", "float") or self.is_enum(t):
            return [f"{ind}dd::hash_mix(h, std::hash<int64_t>{{}}(static_cast<int64_t>({expr})));"]
        if self.is_class(t):
            return [f"{ind}dd::hash_mix(h, hash_{t.name}({expr}));"]
        if t.name == "optional":
            return [f"{ind}if ({expr}) {{", *self.hash_lines(t.args[0], f"*({expr})", ind + "  "), f"{ind}}}"]
        if t.name in ("list", "tuple", "frozenset", "set"):
            x = self.tmp()
            return [f"{ind}for (const auto& {x} : {expr}) {{", *self.hash_lines(t.args[0], x, ind + "  "), f"{ind}}}"]
        return []

    # ---- per class: the C++ side of the type ----
    def functions(self, c: Dataclass) -> list[str]:
        q = f"{self.ns}::{c.name}"
        fields = [f for f in self.d.all_fields(c) if not f.private]
        privates = [f for f in self.d.all_fields(c) if f.private]
        n = len(self.slots(c))
        out = [f"// ---- {c.name} ----", f"constexpr Py_ssize_t kSlots_{c.name} = {n};", ""]
        out.append(f"PyObject* new_{c.name}(PyTypeObject* type, {q}&& v) {{")
        out.append("  PyObject* self = type->tp_alloc(type, 0);")
        out.append("  if (!self) return nullptr;")
        out.append(f"  void* at = reinterpret_cast<char*>(self) + dd::value_offset<{q}>(kSlots_{c.name});")
        out.append(f"  reinterpret_cast<dd::Object*>(self)->value = new (at) {q}(std::move(v));")
        out += ["  return self;", "}", ""]
        out.append(f"void set_{c.name}({q}& v, const char* k, PyObject* val, dd::Errors& e, const std::string& prefix) {{")
        for i, f in enumerate(fields):
            out.append(f'  {"if" if i == 0 else "else if"} (std::strcmp(k, "{f.name}") == 0) {{')
            out += self.read(f.type, "val", f"v.{member(f.name)}", f'prefix + "{f.name}"', "    ")
            out.append("  }")
        out += ["}", ""]
        out.append(f"void read_{c.name}(PyObject* in, {q}& v, dd::Errors& e, const std::string& prefix) {{")
        out.append(f"  if (PyObject_TypeCheck(in, g_type_{c.name})) {{ v = dd::value<{q}>(in); return; }}")
        out.append("  const bool mapping = PyDict_Check(in);")
        for f in fields:
            h = self.tmp()
            out.append(f"  {{ dd::Ref {h}; if (PyObject* x = dd::field_of(in, mapping, {self.key(f.name)}, {h})) set_{c.name}(v, \"{f.name}\", x, e, prefix);")
            out.append(f'    {"else e.add(prefix + " + chr(34) + f.name + chr(34) + ", " + chr(34) + "missing" + chr(34) + ");" if f.required else ""} }}')
        if c.name in self.m.hooks.get("after_read", []):
            out.append(f"  {self.ns}::after_read(v);")
        out += ["  e.add_all(validate(v), prefix);", "}", ""]
        out.append(f"PyObject* dump_{c.name}(const {q}& v, bool json) {{")
        out.append("  PyObject* d = PyDict_New();")
        for f in fields:
            out.append(f"  {{ dd::Ref x(json ? {self.py(f.type, 'v.' + member(f.name), 'json')} : {self.py(f.type, 'v.' + member(f.name), 'python')}); PyDict_SetItem(d, {self.key(f.name)}, x.get()); }}")
        for owner in self.lineage(c):  # computed fields: Pydantic dumps them after the fields
            for meth in owner.methods:
                if meth.name in self.computed.get(owner.name, []):
                    priv = f", {self.ns}::{owner.name}Private{{}}" if self.m.privates(owner) else ""
                    call = f"{self.ns}::{meth.name}(v{priv})"
                    out.append(f"  {{ dd::Ref x({self.py(meth.returns, call, 'json')}); PyDict_SetItem(d, {self.key(meth.name)}, x.get()); }}")
        out += ["  return d;", "}", ""]
        out.append(f"std::size_t hash_{c.name}(const {q}& v) {{")
        out.append("  std::size_t h = 0;")
        for f in fields:
            out += self.hash_lines(f.type, f"v.{member(f.name)}", "  ")
        out += ["  return h;", "}", ""]
        if privates:
            out.append(f"{q}Private read_private_{c.name}(PyObject* self) {{")
            out.append(f"  {q}Private p;")
            out.append("  dd::Errors e;  // a private value that does not read is left out")
            for f in privates:
                s = self.tmp()
                out.append(f"  if (PyObject* {s} = dd::slots(self)[{self.index(c, f.name)}]) {{")
                out += self.read(f.type, s, f"p.{member(f.name)}", f'std::string("{f.name}")', "    ")
                out.append("  }")
            out += ["  return p;", "}", ""]
        # the type's slots
        out.append(f"PyObject* get_{c.name}(PyObject* self, void* closure) {{")
        out.append("  const Py_ssize_t i = reinterpret_cast<intptr_t>(closure);")
        out.append("  PyObject*& slot = dd::slots(self)[i];")
        out.append("  if (slot) return Py_NewRef(slot);")
        out.append(f"  const {q}& v = dd::value<{q}>(self);")
        out.append("  switch (i) {")
        for i, (owner, kind, x) in enumerate(self.slots(c)):
            if owner is not c:
                continue
            if kind == "field" and x.private:
                out.append(f"    case {i}: slot = PyDict_New(); break;")
            elif kind == "field":
                out.append(f"    case {i}: slot = {self.py(x.type, 'v.' + member(x.name), 'attr')}; break;")
            else:
                priv = f", read_private_{c.name}(self)" if self.m.privates(c) else ""
                out.append(f"    case {i}: try {{ slot = {self.py(x.returns, f'{self.ns}::{x.name}(v{priv})', 'attr')}; }} catch (const std::exception& ex) {{ PyErr_SetString(PyExc_RuntimeError, ex.what()); return nullptr; }} break;")
        out += ["    default: PyErr_SetString(PyExc_AttributeError, \"no such slot\"); return nullptr;", "  }",
                "  return slot ? Py_NewRef(slot) : nullptr;", "}", ""]
        out.append(f"PyObject* tp_new_{c.name}(PyTypeObject* type, PyObject*, PyObject*) {{ return new_{c.name}(type, {q}()); }}")
        out.append("")
        out.append(f"int tp_init_{c.name}(PyObject* self, PyObject* args, PyObject* kw) {{")
        out.append(f'  if (args && PyTuple_GET_SIZE(args) > 0) {{ PyErr_SetString(PyExc_TypeError, "{c.name}() takes keyword arguments only"); return -1; }}')
        out.append("  dd::Errors e;")
        out.append(f"  {q} v;")
        out.append("  dd::Ref empty;")
        out.append("  if (!kw) { empty = dd::Ref(PyDict_New()); kw = empty.get(); }")
        out.append(f'  read_{c.name}(kw, v, e, "");')
        out.append(f'  if (!e.empty()) {{ dd::raise(g_validation_error, "{c.name}", kw, e); return -1; }}')
        out.append(f"  dd::value<{q}>(self) = std::move(v);")
        out += ["  return 0;", "}", ""]
        out.append(f"int tp_traverse_{c.name}(PyObject* self, visitproc visit, void* arg) {{")
        out.append(f"  for (Py_ssize_t i = 0; i < kSlots_{c.name}; ++i) Py_VISIT(dd::slots(self)[i]);")
        out += ["  Py_VISIT(Py_TYPE(self));", "  return 0;", "}", ""]
        out.append(f"int tp_clear_{c.name}(PyObject* self) {{")
        out.append(f"  for (Py_ssize_t i = 0; i < kSlots_{c.name}; ++i) Py_CLEAR(dd::slots(self)[i]);")
        out += ["  return 0;", "}", ""]
        out.append(f"void tp_dealloc_{c.name}(PyObject* self) {{")
        out.append("  PyTypeObject* type = Py_TYPE(self);")
        out.append("  PyObject_GC_UnTrack(self);")
        out.append(f"  tp_clear_{c.name}(self);")
        out.append(f"  dd::value<{q}>(self).~{c.name}();")
        out.append("  type->tp_free(self);")
        out += ["  Py_DECREF(type);", "}", ""]
        privs = [(self.index(c, f.name), f.name) for f in privates]
        out.append(f"int tp_setattro_{c.name}(PyObject* self, PyObject* name, PyObject* value) {{")
        for i, p in privs:
            out.append(f'  if (PyUnicode_CompareWithASCIIString(name, "{p}") == 0 && value) {{ Py_XSETREF(dd::slots(self)[{i}], Py_NewRef(value)); return 0; }}')
        out.append("  dd::Errors e;")
        out.append("  std::string field;")
        out.append("  dd::as_str(name, field);")
        out.append('  e.add(field, "frozen_instance");')
        out.append(f'  dd::raise(g_validation_error, "{c.name}", value ? value : Py_None, e);')
        out += ["  return -1;", "}", ""]
        out.append(f"PyObject* tp_richcompare_{c.name}(PyObject* self, PyObject* other, int op) {{")
        out.append("  if ((op != Py_EQ && op != Py_NE) || Py_TYPE(self) != Py_TYPE(other)) Py_RETURN_NOTIMPLEMENTED;")
        out.append(f"  bool same = dd::value<{q}>(self) == dd::value<{q}>(other);")
        for i, _ in privs:
            out.append(f"  if (same) {{")
            out.append(f"    PyObject* a = dd::slots(self)[{i}]; PyObject* b = dd::slots(other)[{i}];")
            out.append("    const bool ea = !a || PyDict_GET_SIZE(a) == 0, eb = !b || PyDict_GET_SIZE(b) == 0;")
            out.append("    same = (ea && eb) || (a && b && PyObject_RichCompareBool(a, b, Py_EQ) == 1);")
            out.append("  }")
        out += ["  return dd::py_bool(op == Py_EQ ? same : !same);", "}", ""]
        out.append(f"Py_hash_t tp_hash_{c.name}(PyObject* self) {{")
        out.append(f"  Py_hash_t h = static_cast<Py_hash_t>(hash_{c.name}(dd::value<{q}>(self)));")
        out += ["  return h == -1 ? -2 : h;", "}", ""]
        out.append(f"PyObject* tp_repr_{c.name}(PyObject* self) {{")
        out.append(f'  std::string s = "{c.name}(";')
        for i, f in enumerate(fields):
            out.append(f'  {{ dd::Ref v(PyObject_GetAttr(self, {self.key(f.name)})); dd::Ref r(v ? PyObject_Repr(v.get()) : nullptr); std::string t; if (r) dd::as_str(r.get(), t); s += "{", " if i else ""}{f.name}=" + t; }}')
        out += ['  return PyUnicode_FromString((s + ")").c_str());', "}", ""]
        # methods
        out.append(f"PyObject* model_validate_{c.name}(PyObject* cls, PyObject* data) {{")
        out.append("  if (PyObject_TypeCheck(data, reinterpret_cast<PyTypeObject*>(cls))) return Py_NewRef(data);")
        out.append("  dd::Errors e;")
        out.append(f'  if (!PyDict_Check(data)) {{ e.add("", "model_type"); return dd::raise(g_validation_error, "{c.name}", data, e); }}')
        out.append(f"  {q} v;")
        out.append(f'  read_{c.name}(data, v, e, "");')
        out.append(f'  if (!e.empty()) return dd::raise(g_validation_error, "{c.name}", data, e);')
        out += [f"  return new_{c.name}(reinterpret_cast<PyTypeObject*>(cls), std::move(v));", "}", ""]
        out.append(f"PyObject* model_dump_{c.name}(PyObject* self, PyObject* args, PyObject* kw) {{")
        out.append('  static const char* names[] = {"mode", "exclude", "exclude_none", nullptr};')
        out.append('  const char* mode = "python";')
        out.append("  PyObject* exclude = Py_None;")
        out.append("  int exclude_none = 0;")
        out.append('  if (!PyArg_ParseTupleAndKeywords(args, kw, "|$sOp", const_cast<char**>(names), &mode, &exclude, &exclude_none)) return nullptr;')
        out.append(f'  PyObject* all = dump_{c.name}(dd::value<{q}>(self), std::strcmp(mode, "json") == 0);')
        out.append("  if (exclude == Py_None && !exclude_none) return all;")
        out.append("  dd::Ref owned(all);")
        out.append("  PyObject* d = PyDict_New();")
        out.append("  Py_ssize_t pos = 0;")
        out.append("  PyObject *k, *v;")
        out.append("  while (PyDict_Next(all, &pos, &k, &v)) {")
        out.append("    if (exclude != Py_None && PySequence_Contains(exclude, k) == 1) continue;")
        out.append("    if (exclude_none && v == Py_None) continue;")
        out.append("    PyDict_SetItem(d, k, v);")
        out += ["  }", "  PyErr_Clear();", "  return d;", "}", ""]
        out.append(f"PyObject* model_copy_{c.name}(PyObject* self, PyObject* args, PyObject* kw) {{")
        out.append('  static const char* names[] = {"update", "deep", nullptr};')
        out.append("  PyObject* update = Py_None;")
        out.append("  int deep = 0;")
        out.append('  if (!PyArg_ParseTupleAndKeywords(args, kw, "|$Op", const_cast<char**>(names), &update, &deep)) return nullptr;')
        out.append(f"  {q} v = dd::value<{q}>(self);")
        out.append("  if (update != Py_None && PyDict_Check(update)) {")
        out.append("    dd::Errors ignored;  // Pydantic's model_copy does not validate the update")
        out.append("    Py_ssize_t pos = 0;")
        out.append("    PyObject *k, *val;")
        out.append("    std::string key;")
        out.append(f'    while (PyDict_Next(update, &pos, &k, &val)) if (dd::as_str(k, key)) set_{c.name}(v, key.c_str(), val, ignored, "");')
        out.append("  }")
        out.append(f"  PyObject* copy = new_{c.name}(Py_TYPE(self), std::move(v));")
        for i, _ in privs:
            out.append(f"  if (copy && dd::slots(self)[{i}]) dd::slots(copy)[{i}] = PyDict_Copy(dd::slots(self)[{i}]);")
        out += ["  return copy;", "}", ""]
        for meth in c.methods:
            if meth.name in self.properties.get(c.name, []):
                continue
            priv = f", read_private_{c.name}(self)" if self.m.privates(c) else ""
            ret = self.py(meth.returns, "r", "attr") if meth.returns else "Py_NewRef(Py_None)"
            out.append(f"PyObject* method_{c.name}_{meth.name}(PyObject* self, PyObject*) {{")
            out.append(f"  try {{ auto r = {self.ns}::{meth.name}(dd::value<{q}>(self){priv}); return {ret}; }}")
            out.append("  catch (const std::exception& ex) { PyErr_SetString(PyExc_RuntimeError, ex.what()); return nullptr; }")
            out += ["}", ""]
        # tables
        out.append(f"PyGetSetDef getset_{c.name}[] = {{")
        for i, (owner, kind, x) in enumerate(self.slots(c)):
            if owner is c:
                out.append(f'    {{"{x.name}", get_{c.name}, nullptr, nullptr, reinterpret_cast<void*>(static_cast<intptr_t>({i}))}},')
        out += ["    {nullptr, nullptr, nullptr, nullptr, nullptr}};", ""]
        out.append(f"PyMethodDef methods_{c.name}[] = {{")
        out.append(f'    {{"model_validate", reinterpret_cast<PyCFunction>(model_validate_{c.name}), METH_O | METH_CLASS, nullptr}},')
        out.append(f'    {{"model_dump", reinterpret_cast<PyCFunction>(reinterpret_cast<void (*)()>(model_dump_{c.name})), METH_VARARGS | METH_KEYWORDS, nullptr}},')
        out.append(f'    {{"model_copy", reinterpret_cast<PyCFunction>(reinterpret_cast<void (*)()>(model_copy_{c.name})), METH_VARARGS | METH_KEYWORDS, nullptr}},')
        for meth in c.methods:
            if meth.name not in self.properties.get(c.name, []):
                out.append(f'    {{"{meth.name}", method_{c.name}_{meth.name}, METH_NOARGS, nullptr}},')
        out += ["    {nullptr, nullptr, 0, nullptr}};", ""]
        out.append(f"PyType_Slot slots_{c.name}[] = {{")
        for slot, fn in (("Py_tp_new", f"tp_new_{c.name}"), ("Py_tp_init", f"tp_init_{c.name}"), ("Py_tp_dealloc", f"tp_dealloc_{c.name}"),
                         ("Py_tp_traverse", f"tp_traverse_{c.name}"), ("Py_tp_clear", f"tp_clear_{c.name}"),
                         ("Py_tp_setattro", f"tp_setattro_{c.name}"), ("Py_tp_richcompare", f"tp_richcompare_{c.name}"),
                         ("Py_tp_hash", f"tp_hash_{c.name}"), ("Py_tp_repr", f"tp_repr_{c.name}"),
                         ("Py_tp_getset", f"getset_{c.name}"), ("Py_tp_methods", f"methods_{c.name}")):
            out.append(f"    {{{slot}, reinterpret_cast<void*>({fn})}},")
        out += ["    {0, nullptr}};", ""]
        out.append(f"PyType_Spec spec_{c.name} = {{\"{self.module}.{c.name}\", static_cast<int>(dd::basic_size<{q}>(kSlots_{c.name})), 0,")
        out += ["    Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE | Py_TPFLAGS_HAVE_GC, slots_" + c.name + "};", ""]
        return out

    def source(self) -> str:
        classes = self.d.ordered()
        body: list[str] = []
        for c in classes:
            body += self.functions(c)
        out = ["// Generated by driftdomain (C API backend) from the DriftSpec domain: do not edit.",
               '#include "driftdomain/capi.hpp"', '#include "model.hpp"', "", "#include <cstring>", "#include <new>", "",
               "namespace {", "", "PyObject* g_validation_error = nullptr;"]
        out += [f"PyTypeObject* g_type_{c.name} = nullptr;" for c in classes]
        out += [f"PyObject* g_enum_{e.name}[{len(e.values)}] = {{}};" for e in self.d.enums]
        out += [f"PyObject* {self.key(n)} = nullptr;" for n in sorted(self.names | {f.name for c in classes for f in self.d.all_fields(c)})]
        out += [""]
        for c in classes:
            q = f"{self.ns}::{c.name}"
            out += [f"PyObject* new_{c.name}(PyTypeObject* type, {q}&& v);", f"void read_{c.name}(PyObject* in, {q}& v, dd::Errors& e, const std::string& prefix);",
                    f"PyObject* dump_{c.name}(const {q}& v, bool json);", f"std::size_t hash_{c.name}(const {q}& v);"]
        out += [""] + body
        # module functions (hand-written in C++, declared in the configuration)
        defs = []
        for name, spec in self.module_functions.items():
            ret = Type.parse(spec["returns"])
            args = spec.get("args", [])
            fmt = "".join("s" if a == "str" else "L" for a in args)
            out.append(f"PyObject* function_{name}(PyObject*, PyObject* args) {{")
            for i, a in enumerate(args):
                out.append(f"  {'const char*' if a == 'str' else 'long long'} a{i} = {{}};")
            refs = ", ".join(f"&a{i}" for i in range(len(args)))
            out.append(f'  if (!PyArg_ParseTuple(args, "{fmt}"{", " + refs if refs else ""})) return nullptr;')
            call = f"{self.ns}::{name}({', '.join(f'a{i}' for i in range(len(args)))})"
            out.append(f"  try {{ auto r = {call}; return {self.py(ret, 'r', 'attr')}; }}")
            out.append("  catch (const std::exception& ex) { PyErr_SetString(PyExc_RuntimeError, ex.what()); return nullptr; }")
            out += ["}", ""]
            defs.append(f'    {{"{name}", function_{name}, METH_VARARGS, nullptr}},')
        out += ["PyMethodDef module_functions[] = {", *defs, "    {nullptr, nullptr, 0, nullptr}};", ""]
        # the module
        out += ["PyModuleDef module_def = {PyModuleDef_HEAD_INIT, \"" + self.module + "\", \"Generated by driftdomain\", -1, module_functions, nullptr, nullptr, nullptr, nullptr};", "", "}  // namespace", "",
                f"PyMODINIT_FUNC PyInit_{self.module}(void) {{",
                "  dd::Ref m(PyModule_Create(&module_def));",
                "  if (!m) return nullptr;",
                '  { dd::Ref core(PyImport_ImportModule("pydantic_core")); if (!core) return nullptr; g_validation_error = PyObject_GetAttrString(core.get(), "ValidationError"); if (!g_validation_error) return nullptr; }']
        for n in sorted(self.names):
            out.append(f'  {self.key(n)} = PyUnicode_InternFromString("{n}");')
        for e in self.d.enums:
            target = self.enums.get(e.name)
            if target:
                mod, _, cls = target.rpartition(".")
                out.append(f'  {{ dd::Ref mod(PyImport_ImportModule("{mod}")); if (!mod) return nullptr; dd::Ref cls(PyObject_GetAttrString(mod.get(), "{cls}")); if (!cls) return nullptr;')
                for i, v in enumerate(e.values):
                    out.append(f'    g_enum_{e.name}[{i}] = PyObject_CallFunction(cls.get(), "s", "{v}"); if (!g_enum_{e.name}[{i}]) return nullptr;')
                out.append("  }")
            else:
                for i, v in enumerate(e.values):
                    out.append(f'  g_enum_{e.name}[{i}] = PyUnicode_InternFromString("{v}");')
        for c in classes:
            bases = f"PyTuple_Pack(1, reinterpret_cast<PyObject*>(g_type_{c.base}))" if c.base else "nullptr"
            out.append(f"  {{ dd::Ref bases({bases}); g_type_{c.name} = reinterpret_cast<PyTypeObject*>(PyType_FromSpecWithBases(&spec_{c.name}, bases.get())); }}")
            out.append(f"  if (!g_type_{c.name}) return nullptr;")
            fields = [f.name for f in self.d.all_fields(c) if not f.private]
            out.append("  { dd::Ref fields(PyDict_New());")
            for f in fields:
                out.append(f"    PyDict_SetItem(fields.get(), {self.key(f)}, Py_None);")
            out.append(f'    PyObject_SetAttrString(reinterpret_cast<PyObject*>(g_type_{c.name}), "model_fields", fields.get()); }}')
            out.append(f'  if (PyModule_AddObjectRef(m.get(), "{c.name}", reinterpret_cast<PyObject*>(g_type_{c.name})) < 0) return nullptr;')
        out += ["  return m.release();", "}"]
        return "\n".join(out) + "\n"
