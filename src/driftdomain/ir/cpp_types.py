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
    def records(inner: str) -> bool:
        """A collection whose members are themselves collections or maps holds records, read as written."""
        return inner.startswith(("map<", "list<", "set<"))

    @staticmethod
    def element(text: str, enums: dict | None = None) -> str:
        """The C++ type of a type text: a primitive, a quantity, or a list, set or map of them; an enum inside one
        (named in `enums`) is the enum's own C++ type, a set of one in its texts' order (DS-1382)."""
        text = text.strip()
        enums = enums or {}
        if text in enums:
            return enums[text].cpp
        if text.startswith("quantity<"):
            return "double"
        for outer, cpp in CppTypes.COLLECTIONS:
            if text.startswith(outer):
                return CppTypes.collection(cpp, text[len(outer):-1].strip(), enums)
        if text.startswith("map<"):
            k, v = text[4:-1].split(",", 1)
            key = "std::string" if k.strip() in enums else CppTypes.element(k)  # a key is a text: no reader holds it to an enum
            return f"std::map<{key}, {CppTypes.element(v, enums)}>"
        if text in CppTypes.PRIMITIVES:
            return CppTypes.PRIMITIVES[text]
        # a domain's type family or enum inside a map, a list or a set: the engine reads it (DS-971), not yet the generator
        raise ValueError(f"no C++ type for {text}: a type family or an enum inside a map, a list or a set is read by the"
                         " engine since DS-971, not yet by the generator")

    @staticmethod
    def collection(cpp: str, inner: str, enums: dict) -> str:
        """The C++ type of a list or a set, `cpp`, of what `inner` says."""
        if CppTypes.records(inner):  # records: each member as written (the engine's ValueCheck)
            return f"{cpp}<drift::dd::store::Ojson>"
        if inner in enums and cpp == "std::set":
            return f"drift::dd::store::EnumSet<{enums[inner].cpp}>"
        return f"{cpp}<{CppTypes.element(inner, enums)}>"

    @staticmethod
    def value(a: Attribute) -> str:
        """The C++ type of the attribute's value, without optional."""
        return a.enum.cpp if a.enum else CppTypes.element(str(a.type), a.inner_enums)

    @staticmethod
    def header(a: Attribute) -> str:
        """The type as the entity's header writes it: an enum unqualified, as it lives in the entity's namespace."""
        return a.enum.type_name if a.enum else CppTypes.value(a)

    @staticmethod
    def member(a: Attribute) -> str:
        """The struct member's type: optional when the attribute is optional and has no default."""
        return f"std::optional<{CppTypes.header(a)}>" if a.optional and not a.has_default else CppTypes.header(a)

    @staticmethod
    def member_literal(a: Attribute, value: object) -> str:
        """A member of a collection's default: a value of its enum, or a literal."""
        return f"{a.element_enum.cpp}::{Names.ident(value)}" if a.element_enum else json.dumps(value)

    @staticmethod
    def initializer(a: Attribute, value: object) -> str:
        """A C++ initializer for a default written in the IR."""
        if a.enum:
            return f"{a.enum.type_name}::{Names.ident(value)}"
        if isinstance(value, bool):
            return "true" if value else "false"
        if isinstance(value, (int, float)):
            return repr(value)
        if isinstance(value, str):
            return json.dumps(value)
        if isinstance(value, list):
            return "{" + ", ".join(CppTypes.member_literal(a, v) for v in value) + "}"
        if isinstance(value, dict):  # a map's default: its pairs
            return "{" + ", ".join(f"{{{json.dumps(k)}, {CppTypes.member_literal(a, v)}}}" for k, v in value.items()) + "}"
        raise ValueError(f"no C++ literal for {value!r}")
