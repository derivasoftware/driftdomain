"""The nanobind binding: each dataclass with the face of a Pydantic model."""
from __future__ import annotations

from driftdomain.cpp import CppModel, member
from driftdomain.domain import Dataclass, Domain, Field, Type


class Binding:
    def __init__(self, domain: Domain, model: CppModel, module: str, enums: dict[str, str], properties: dict[str, list[str]]):
        self.d = domain
        self.m = model
        self.ns = model.ns
        self.module = module
        self.enums = enums  # enum name -> "pkg.module.Class" of an existing Python enum
        self.properties = properties
        self.n = 0

    def tmp(self) -> str:
        self.n += 1
        return f"t{self.n}"

    def is_enum(self, t: Type) -> bool:
        return t.name in self.m.enum_names

    def is_class(self, t: Type) -> bool:
        return self.d.by_name(t.name) is not None

    # ---- Python -> C++ ----
    def read(self, t: Type, src: str, dst: str, key: str, ind: str) -> list[str]:
        scalar = {"str": ("as_str", "string_type"), "int": ("as_int", "int_type"), "bool": ("as_bool", "bool_parsing"),
                  "float": ("as_float", "float_type")}
        if t.name in scalar:
            fn, err = scalar[t.name]
            v = self.tmp()
            return [f"{ind}if (auto {v} = dd::{fn}({src})) {dst} = *{v};", f'{ind}else e.add({key}, "{err}");']
        if self.is_enum(t):
            values = " or ".join(f"'{v}'" for v in next(x for x in self.d.enums if x.name == t.name).values)
            s, x = self.tmp(), self.tmp()
            return [f"{ind}{{",
                    f"{ind}  auto {s} = dd::as_str({src});",
                    f"{ind}  auto {x} = {s} ? {self.ns}::{t.name}_from(*{s}) : std::nullopt;",
                    f"{ind}  if ({x}) {dst} = *{x};",
                    f'{ind}  else e.add({key}, "enum", "{values}");',
                    f"{ind}}}"]
        if self.is_class(t):
            return [f'{ind}{dst} = read_{t.name}({src}, e, {key} + ".");']
        if t.name == "optional":
            v = self.tmp()
            return [f"{ind}if ({src}.is_none()) {dst}.reset();",
                    f"{ind}else {{",
                    f"{ind}  {self.m.ctype(t.args[0], True)} {v}{{}};",
                    *self.read(t.args[0], src, v, key, ind + "  "),
                    f"{ind}  {dst} = {v};",
                    f"{ind}}}"]
        if t.name in ("list", "tuple", "frozenset", "set"):
            item, v = self.tmp(), self.tmp()
            add = "push_back" if t.name in ("list", "tuple") else "insert"
            err = {"list": "list_type", "tuple": "tuple_type", "frozenset": "frozen_set_type", "set": "set_type"}[t.name]
            return [f'{ind}if (!dd::is_iterable({src})) e.add({key}, "{err}");',
                    f"{ind}else {{",
                    f"{ind}  {dst}.clear();",
                    f"{ind}  for (nb::handle {item} : {src}) {{",
                    f"{ind}    {self.m.ctype(t.args[0], True)} {v}{{}};",
                    *self.read(t.args[0], item, v, key, ind + "    "),
                    f"{ind}    {dst}.{add}({v});",
                    f"{ind}  }}",
                    f"{ind}}}"]
        if t.name == "dict":
            k, val, kv, vv = self.tmp(), self.tmp(), self.tmp(), self.tmp()
            return [f'{ind}if (!nb::isinstance<nb::dict>({src})) e.add({key}, "dict_type");',
                    f"{ind}else {{",
                    f"{ind}  for (auto [{k}, {val}] : nb::borrow<nb::dict>({src})) {{",
                    f"{ind}    {self.m.ctype(t.args[0], True)} {kv}{{}};",
                    *self.read(t.args[0], k, kv, key, ind + "    "),
                    f"{ind}    {self.m.ctype(t.args[1], True)} {vv}{{}};",
                    *self.read(t.args[1], val, vv, key, ind + "    "),
                    f"{ind}    {dst}[{kv}] = {vv};",
                    f"{ind}  }}",
                    f"{ind}}}"]
        raise ValueError(f"driftdomain cannot read type {t}")

    # ---- C++ -> Python (mode: attr = the attribute's value, python / json = model_dump) ----
    def py(self, t: Type, expr: str, mode: str) -> str:
        if t.name in ("str", "int", "bool", "float"):
            return f"nb::cast({expr})"
        if self.is_enum(t):
            target = self.enums.get(t.name)
            if mode == "json" or not target:
                return f"nb::cast({self.ns}::name({expr}))"
            mod, _, cls = target.rpartition(".")
            return f'dd::py_enum("{mod}", "{cls}", {self.ns}::name({expr}))'
        if self.is_class(t):
            return f"nb::cast({expr})" if mode == "attr" else f"nb::object(dump_{t.name}({expr}, {'true' if mode == 'json' else 'false'}))"
        if t.name == "optional":
            return f"(({expr}) ? nb::object({self.py(t.args[0], '*(' + expr + ')', mode)}) : nb::none())"
        if t.name in ("list", "tuple", "frozenset", "set"):
            x, l = self.tmp(), self.tmp()
            inner = self.py(t.args[0], x, mode)
            wrap = {"list": f"nb::object({l})", "tuple": f"nb::object(nb::tuple({l}))", "frozenset": f"dd::frozenset({l})",
                    "set": f"nb::object(dd::imported(\"builtins\", \"set\")({l}))"}[t.name]
            if mode == "json":
                wrap = f"nb::object({l})"
            return f"[&] {{ nb::list {l}; for (const auto& {x} : {expr}) {l}.append({inner}); return {wrap}; }}()"
        raise ValueError(f"driftdomain cannot write type {t}")

    # ---- per class ----
    def class_code(self, c: Dataclass) -> list[str]:
        q = f"{self.ns}::{c.name}"
        fields = [f for f in self.d.all_fields(c) if not f.private]
        out = [f"// ---- {c.name} ----"]
        # set one field from a Python value
        out.append(f"void set_{c.name}({q}& v, const std::string& k, nb::handle val, dd::Errors& e, const std::string& prefix) {{")
        for i, f in enumerate(fields):
            out.append(f'  {"if" if i == 0 else "else if"} (k == "{f.name}") {{')
            out += self.read(f.type, "val", f"v.{member(f.name)}", f'prefix + "{f.name}"', "    ")
            out.append("  }")
        out += ["  // any other key is ignored, as Pydantic's default extra='ignore' does", "}", ""]
        # read the whole class from a dict, another model, or itself
        out.append(f"{q} read_{c.name}(nb::handle in, dd::Errors& e, const std::string& prefix) {{")
        out.append(f"  if (nb::isinstance<{q}>(in)) return nb::cast<{q}>(in);")
        out.append("  const bool mapping = nb::isinstance<nb::dict>(in);")
        out.append(f"  {q} v;")
        for f in fields:
            out.append(f'  if (nb::object x = dd::field_of(in, mapping, "{f.name}"); x.is_valid()) set_{c.name}(v, "{f.name}", x, e, prefix);')
            if f.required:
                out.append(f'  else e.add(prefix + "{f.name}", "missing");')
        out += ["  e.add_all(validate(v), prefix);", "  return v;", "}", ""]
        # dump
        out.append(f"nb::dict dump_{c.name}(const {q}& v, bool json) {{")
        out.append("  nb::dict d;")
        for f in fields:
            out.append(f'  d["{f.name}"] = json ? {self.py(f.type, "v." + member(f.name), "json")} : {self.py(f.type, "v." + member(f.name), "python")};')
        out += ["  return d;", "}", ""]
        # hash
        out.append(f"std::size_t hash_{c.name}(const {q}& v) {{")
        out.append("  std::size_t h = 0;")
        for f in fields:
            out += self.hash_lines(f.type, f"v.{member(f.name)}", "  ")
        out += ["  return h;", "}", ""]
        # the private part, read for the hand-written methods
        if self.m.privates(c):
            out.append(f"{q}Private read_private_{c.name}(nb::handle self) {{")
            out.append(f"  {q}Private p;")
            out.append("  dd::Errors e;  // a private value that does not read is left out, not raised")
            for f in self.m.privates(c):
                out += self.read(f.type, f'dd::private_dict(self, "{f.name}")', f"p.{member(f.name)}", f'std::string("{f.name}")', "  ")
            out += ["  return p;", "}", ""]
        return out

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

    def lineage(self, c: Dataclass) -> list[Dataclass]:
        """The class and its bases, the base first."""
        base = self.d.by_name(c.base) if c.base else None
        return (self.lineage(base) if base else []) + [c]

    def class_binding(self, c: Dataclass) -> list[str]:
        q = f"{self.ns}::{c.name}"
        base = f", {self.ns}::{c.base}" if c.base else ""
        fields = [f for f in self.d.all_fields(c) if not f.private]
        privates = [f.name for f in self.m.privates(c)]
        props = self.properties.get(c.name, [])
        out = [f'  nb::class_<{q}{base}>(m, "{c.name}", nb::dynamic_attr())']
        out.append(f'      .def("__init__", [](nb::handle self, nb::kwargs kw) {{')
        out.append("        dd::Errors e;")
        out.append(f'        {q} v = read_{c.name}(kw, e, "");')
        out.append(f'        if (!e.empty()) e.raise("{c.name}", kw);')
        out.append(f"        new (nb::inst_ptr<{q}>(self)) {q}(std::move(v));")
        out.append("        nb::inst_mark_ready(self);")
        out.append("      })")
        out.append(f'      .def_static("model_validate", [](nb::handle data) -> nb::object {{')
        out.append(f"        if (nb::isinstance<{q}>(data)) return nb::borrow(data);")
        out.append("        dd::Errors e;")
        out.append(f'        if (!nb::isinstance<nb::dict>(data)) {{ e.add("", "model_type"); e.raise("{c.name}", data); }}')
        out.append(f'        {q} v = read_{c.name}(data, e, "");')
        out.append(f'        if (!e.empty()) e.raise("{c.name}", data);')
        out.append("        return nb::cast(std::move(v));")
        out.append("      })")
        names = ", ".join(f'"{f.name}"' for f in fields)
        out.append(f'      .def_prop_ro_static("model_fields", [](nb::handle) {{ nb::dict d; for (const char* f : {{{names}}}) d[f] = nb::none(); return d; }})')
        # No property per field: a field's Python value lives in the instance's __dict__, as Pydantic's
        # do, so a read is a plain dict lookup. It is built on the first read, when the lookup misses and
        # Python calls __getattr__; the model is frozen, so the value never goes stale.
        out.append('      .def("__getattr__", [](nb::handle self, const std::string& name) -> nb::object {')
        out.append(f"        const auto& v = nb::cast<const {q}&>(self);")
        out.append("        nb::object value;")
        branch = "if"
        for f in self.d.all_fields(c):
            if f.private:
                out.append(f'        {branch} (name == "{f.name}") value = nb::dict();')
            else:
                out.append(f'        {branch} (name == "{f.name}") value = {self.py(f.type, "v." + member(f.name), "attr")};')
            branch = "else if"
        for owner in self.lineage(c):
            for meth in owner.methods:
                if meth.name in self.properties.get(owner.name, []):
                    priv = f", read_private_{owner.name}(self)" if self.m.privates(owner) else ""
                    ret = self.py(meth.returns, f"{self.ns}::{meth.name}(v{priv})", "attr")
                    out.append(f'        {branch} (name == "{meth.name}") value = {ret};')
                    branch = "else if"
        out.append("        else {")
        out.append(f'          PyErr_Format(PyExc_AttributeError, "\'{c.name}\' object has no attribute \'%s\'", name.c_str());')
        out.append("          throw nb::python_error();")
        out.append("        }")
        out.append("        dd::state(self)[name.c_str()] = value;")
        out.append("        return value;")
        out.append("      })")
        for meth in c.methods:
            if meth.name in props:
                continue  # a property: read through __getattr__ and cached like a field
            ret = self.py(meth.returns, "r", "attr") if meth.returns else "nb::none()"
            priv = f", read_private_{c.name}(self)" if self.m.privates(c) else ""
            out.append(f'      .def("{meth.name}", [](nb::handle self) {{ auto r = {self.ns}::{meth.name}(nb::cast<const {q}&>(self){priv}); return nb::object({ret}); }})')
        privset = ", ".join(f'"{p}"' for p in privates)
        out.append(f'      .def("__setattr__", [](nb::handle self, const std::string& name, nb::handle value) {{')
        if privates:
            out.append(f"        for (const char* p : {{{privset}}}) if (name == p) {{ dd::state(self)[p] = value; return; }}")
        out.append(f'        dd::frozen("{c.name}", name, value);')
        out.append("      })")
        out.append('      .def("model_dump", [](nb::handle self, const std::string& mode, nb::handle exclude, bool exclude_none) {')
        out.append(f'        nb::dict all = dump_{c.name}(nb::cast<const {q}&>(self), mode == "json");')
        out.append("        if (exclude.is_none() && !exclude_none) return all;")
        out.append("        nb::dict d;")
        out.append("        for (auto [k, v] : all) {")
        out.append('          if (!exclude.is_none() && nb::cast<bool>(exclude.attr("__contains__")(k))) continue;')
        out.append("          if (exclude_none && v.is_none()) continue;")
        out.append("          d[k] = v;")
        out.append("        }")
        out.append("        return d;")
        out.append('      }, "mode"_a = "python", "exclude"_a = nb::none(), "exclude_none"_a = false)')
        out.append('      .def("model_copy", [](nb::handle self, nb::handle update, bool) {')
        out.append(f"        {q} v = nb::cast<const {q}&>(self);")
        out.append("        if (!update.is_none()) {")
        out.append("          dd::Errors ignored;  // Pydantic's model_copy does not validate the update")
        out.append("          for (auto [k, val] : nb::borrow<nb::dict>(update))")
        out.append(f'            if (auto key = dd::as_str(k)) set_{c.name}(v, *key, val, ignored, "");')
        out.append("        }")
        out.append("        nb::object copy = nb::cast(std::move(v));")
        if privates:
            out.append(f"        for (const char* p : {{{privset}}}) dd::state(copy)[p] = nb::dict(dd::private_dict(self, p));")
        out.append("        return copy;")
        out.append('      }, "update"_a = nb::none(), "deep"_a = false)')
        out.append('      .def("__eq__", [](nb::handle self, nb::handle other) -> nb::object {')
        out.append(f"        if (!nb::isinstance<{q}>(other) || !self.type().is(other.type())) return nb::borrow(Py_NotImplemented);")
        out.append(f"        bool same = nb::cast<const {q}&>(self) == nb::cast<const {q}&>(other);")
        if privates:
            out.append(f"        for (const char* p : {{{privset}}}) same = same && dd::private_dict(self, p).equal(dd::private_dict(other, p));")
        out.append("        return nb::cast(same);")
        out.append("      })")
        out.append(f'      .def("__hash__", [](nb::handle self) {{ return hash_{c.name}(nb::cast<const {q}&>(self)); }})')
        out.append('      .def("__repr__", [](nb::handle self) {')
        out.append(f'        std::string s = "{c.name}(";')
        for i, f in enumerate(fields):
            sep = ", " if i else ""
            out.append(f'        s += "{sep}{f.name}=" + nb::cast<std::string>(nb::repr(self.attr("{f.name}")));')
        out.append('        return s + ")";')
        out.append("      });")
        return out

    def source(self) -> str:
        out = ["// Generated by driftdomain from the DriftSpec domain: do not edit.",
               "#include <nanobind/nanobind.h>", "#include <nanobind/stl/string.h>", "#include <nanobind/stl/vector.h>",
               "#include <nanobind/stl/optional.h>", "", '#include "driftdomain/python.hpp"', '#include "model.hpp"', "",
               "namespace nb = nanobind;", "using namespace nb::literals;", "", "namespace {", ""]
        out += [f"{self.ns}::{c.name} read_{c.name}(nb::handle in, dd::Errors& e, const std::string& prefix);" for c in self.d.classes]
        out += [f"nb::dict dump_{c.name}(const {self.ns}::{c.name}& v, bool json);" for c in self.d.classes]
        out += [f"std::size_t hash_{c.name}(const {self.ns}::{c.name}& v);" for c in self.d.classes] + [""]
        for c in self.d.classes:
            out += self.class_code(c)
        out += ["}  // namespace", "", f"NB_MODULE({self.module}, m) {{", '  m.doc() = "Generated by driftdomain";']
        for c in self.d.ordered():
            out += self.class_binding(c)
        out.append("}")
        return "\n".join(out) + "\n"
