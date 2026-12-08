"""The functions that read a written value into its C++ type."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.names import Names


class Parsers:
    """One parse function per type, made once: false when the JSON value is not of the type."""

    SCALARS = {
        "text": "  if (!j.is_string()) return false;\n  out = j.get<std::string>();\n  return true;",
        "int": "  if (!j.is_number_integer()) return false;\n  out = j.get<std::int64_t>();\n  return true;",
        "float": "  if (!j.is_number()) return false;\n  out = j.get<double>();\n  return true;",
        "bool": "  if (!j.is_boolean()) return false;\n  out = j.get<bool>();\n  return true;",
    }
    ALIASES = {"date": "text", "duration": "text"}
    COLLECTIONS = (("list<", "out.push_back(v)"), ("set<", "out.insert(v)"))

    def __init__(self):
        self.parsers: dict[str, tuple[str, str]] = {}  # type key -> (function name, C++ code)

    def code(self) -> str:
        """Every parse function made, in the order made."""
        return "\n\n".join(code for _, code in self.parsers.values())

    def parser(self, a: Attribute) -> str:
        """The name of the function that parses the attribute's type, made if it is the first of its type."""
        key = f"enum:{a.enum.domain}:{a.enum.name}" if a.enum else str(a.type)
        if key in self.parsers:
            return self.parsers[key][0]
        body = self._enum_body(a) if a.enum else self._body(str(a.type))  # an element's function first
        name = f"parse_{len(self.parsers)}"
        self.parsers[key] = (name, f"static bool {name}(const drift::dd::store::Ojson& j, {CppTypes.value(a)}& out) {{\n{body}\n}}")
        return name

    def _of(self, t: str) -> str:
        return self.parser(Attribute("_", t, False, None, False, None, ""))

    @staticmethod
    def _enum_body(a: Attribute) -> str:
        branches = "\n".join(f'  if (s == {json.dumps(v)}) {{ out = {a.enum.cpp}::{Names.ident(v)}; return true; }}'
                             for v in a.enum.values)
        return f"  if (!j.is_string()) return false;\n  const std::string s = j.get<std::string>();\n{branches}\n  return false;"

    def _body(self, t: str) -> str:
        t = t.strip()
        scalar = "float" if t.startswith("quantity<") else self.ALIASES.get(t, t)
        if scalar in self.SCALARS:
            return self.SCALARS[scalar]
        for outer, add in self.COLLECTIONS:
            if t.startswith(outer):
                return self._sequence_body(t[len(outer):-1], add)
        if t.startswith("map<"):
            return self._map_body(t[4:-1].split(",", 1)[1])
        raise ValueError(f"no parser for {t}")

    def _sequence_body(self, inner: str, add: str) -> str:
        sub = self._of(inner)
        return (f"  if (!j.is_array()) return false;\n  out = {{}};\n  for (const auto& e : j) {{\n"
                f"    {CppTypes.element(inner)} v;\n    if (!{sub}(e, v)) return false;\n    {add};\n  }}\n  return true;")

    def _map_body(self, v: str) -> str:
        sub = self._of(v.strip())
        return (f"  if (!j.is_object()) return false;\n  out = {{}};\n  for (const auto& [k, e] : j.items()) {{\n"
                f"    {CppTypes.element(v)} v;\n    if (!{sub}(e, v)) return false;\n    out[k] = v;\n  }}\n  return true;")
