"""The Python annotations and defaults of a domain's attributes (DS-1170)."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.enumeration import Enumeration


class PyTypes:
    """How an attribute's type and default are written in the generated Python: a list as a tuple, a set as a
    frozenset, a map as a dict, an enum (alone or inside one of them) as its enum class."""

    PRIMITIVES = {"text": "str", "date": "str", "duration": "str", "int": "int", "float": "float", "bool": "bool"}
    COLLECTIONS = (("list<", "tuple[{}, ...]"), ("set<", "frozenset[{}]"))

    @staticmethod
    def element(text: str, enums: dict[str, Enumeration] | None = None) -> str:
        """The annotation of a type text: a primitive, a quantity, an enum it names, or a list, set or map of them, at
        any depth."""
        text = text.strip()
        enums = enums or {}
        if text in enums:
            return enums[text].type_name
        if text.startswith("quantity<"):
            return "float"
        for outer, py in PyTypes.COLLECTIONS:
            if text.startswith(outer) and text.endswith(">"):
                return py.format(PyTypes.element(text[len(outer):-1], enums))
        if text.startswith("map<") and text.endswith(">"):
            key, value = PyTypes.split(text[4:-1])
            return f"dict[{PyTypes.element(key, enums)}, {PyTypes.element(value, enums)}]"
        if text in PyTypes.PRIMITIVES:
            return PyTypes.PRIMITIVES[text]
        raise ValueError(f"no Python type for {text}")

    @staticmethod
    def split(pair: str) -> tuple[str, str]:
        """A map's key and value types, split at the comma outside any <>."""
        depth = 0
        for i, c in enumerate(pair):
            depth += {"<": 1, ">": -1}.get(c, 0)
            if c == "," and depth == 0:
                return pair[:i].strip(), pair[i + 1:].strip()
        raise ValueError(f"map<{pair}> has no key and value")

    @staticmethod
    def value(a: Attribute) -> str:
        """The annotation of the attribute's value, without optional."""
        return a.enum.type_name if a.enum else PyTypes.element(str(a.type), a.inner_enums)

    @staticmethod
    def annotation(a: Attribute) -> str:
        """The field's annotation: optional when the attribute is optional and has no default."""
        return f"{PyTypes.value(a)} | None" if a.optional and not a.has_default else PyTypes.value(a)

    @staticmethod
    def default(a: Attribute) -> str | None:
        """The field's default as Python writes it: the domain's, None for an optional one with none, else no default."""
        if a.has_default:
            return PyTypes.literal(a.default, a.enum.type_name if a.enum else None, str(a.type), a.inner_enums)
        return "None" if a.optional else None

    @staticmethod
    def literal(value: object, enum: str | None, text: str, enums: dict[str, Enumeration]) -> str:
        """A value written as the field's type holds it: an enum's value as its member, a list as a tuple, a set as a
        frozenset, a map as a dict."""
        if enum is not None:
            return f"{enum}({json.dumps(value)})"
        text = text.strip()
        for outer, _ in PyTypes.COLLECTIONS:
            if text.startswith(outer) and isinstance(value, list):
                return PyTypes.collection(value, outer, text[len(outer):-1].strip(), enums)
        return repr(value)

    @staticmethod
    def collection(value: list, outer: str, inner: str, enums: dict[str, Enumeration]) -> str:
        """A list's or set's value: a tuple or a frozenset of its members, each written as the inner type holds it."""
        members = ", ".join(PyTypes.literal(v, enums[inner].type_name if inner in enums else None, inner, enums)
                            for v in value)
        if outer == "set<":
            return f"frozenset({{{members}}})" if value else "frozenset()"
        return f"({members},)" if value else "()"
