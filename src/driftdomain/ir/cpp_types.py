"""The C++ types and initializers of a domain's attributes."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.names import Names


class CppTypes:
    """How an attribute's type and default are written in the generated C++."""

    PRIMITIVES = {"text": "std::string", "date": "std::string", "duration": "std::string", "int": "std::int64_t",
                  "float": "double", "bool": "bool"}
    COLLECTIONS = (("list<", "std::vector"), ("set<", "std::set"))

    @staticmethod
    def element(text: str) -> str:
        """The C++ type of a type text: a primitive, a quantity, or a list, set or map of them."""
        text = text.strip()
        if text.startswith("quantity<"):
            return "double"
        for outer, cpp in CppTypes.COLLECTIONS:
            if text.startswith(outer):
                return f"{cpp}<{CppTypes.element(text[len(outer):-1])}>"
        if text.startswith("map<"):
            k, v = text[4:-1].split(",", 1)
            return f"std::map<{CppTypes.element(k)}, {CppTypes.element(v)}>"
        if text in CppTypes.PRIMITIVES:
            return CppTypes.PRIMITIVES[text]
        # a domain's type family or enum inside a map, a list or a set: the engine reads it (DS-971), not yet the generator
        raise ValueError(f"no C++ type for {text}: a type family or an enum inside a map, a list or a set is read by the"
                         " engine since DS-971, not yet by the generator")

    @staticmethod
    def value(a: Attribute) -> str:
        """The C++ type of the attribute's value, without optional."""
        return a.enum.cpp if a.enum else CppTypes.element(str(a.type))

    @staticmethod
    def header(a: Attribute) -> str:
        """The type as the entity's header writes it: an enum unqualified, as it lives in the entity's namespace."""
        return Names.pascal(a.enum.name) if a.enum else CppTypes.value(a)

    @staticmethod
    def member(a: Attribute) -> str:
        """The struct member's type: optional when the attribute is optional and has no default."""
        return f"std::optional<{CppTypes.header(a)}>" if a.optional and not a.has_default else CppTypes.header(a)

    @staticmethod
    def initializer(a: Attribute, value: object) -> str:
        """A C++ initializer for a default written in the IR."""
        if a.enum:
            return f"{Names.pascal(a.enum.name)}::{Names.ident(value)}"
        if isinstance(value, bool):
            return "true" if value else "false"
        if isinstance(value, (int, float)):
            return repr(value)
        if isinstance(value, str):
            return json.dumps(value)
        if isinstance(value, list):
            return "{" + ", ".join(json.dumps(v) for v in value) + "}"
        raise ValueError(f"no C++ literal for {value!r}")
