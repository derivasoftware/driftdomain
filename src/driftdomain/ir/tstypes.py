"""The TypeScript types of a domain's attributes, and how their values cross to the C layer (DS-1367)."""
from __future__ import annotations

from collections.abc import Callable

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.pytypes import PyTypes


class TsTypes:
    """A type as the face gives it, a copy nobody writes, or as it takes it: a list or a set from anything iterable."""

    PRIMITIVES = {"text": "string", "date": "string", "duration": "string", "int": "number", "float": "number", "bool": "boolean"}

    def __init__(self, enum: Callable[[Enumeration], str], gives: bool):
        self.enum: Callable[[Enumeration], str] = enum  # an enum's exported name
        self.gives: bool = gives

    def attribute(self, a: Attribute) -> str:
        """The attribute's type."""
        return self.enum(a.enum) if a.enum else self.element(str(a.type), a.inner_enums)

    def element(self, text: str, enums: dict[str, Enumeration]) -> str:
        """The type of a type text: a primitive, a quantity, an enum it names, or a list, a set or a map of them."""
        outer, inner = self.parts(text, enums)
        if outer in enums:
            return self.enum(enums[outer])
        if outer == "map":
            return f"{{ readonly [key: string]: {self.element(inner, enums)} }}"
        if outer in ("list", "set"):
            of = self.element(inner, enums)
            if not self.gives:
                return f"dd.Items<{of}>"
            return f"dd.Values<{of}>" if outer == "set" else f"readonly {f'({of})' if of.startswith('readonly ') else of}[]"
        return self.PRIMITIVES[outer]

    @staticmethod
    def crossing(a: Attribute) -> str:
        """What dd_face.js takes and gives the attribute's values with."""
        def of(text: str) -> str:
            outer, inner = TsTypes.parts(text, a.inner_enums)
            return f"dd.{outer}({of(inner)})" if inner else "dd.int" if outer == "int" else "dd.plain"
        return "dd.plain" if a.enum else of(str(a.type))

    @staticmethod
    def parts(text: str, enums: dict[str, Enumeration]) -> tuple[str, str]:
        """A type text as list, set or map and what it holds, or as a name and nothing; a map's key is a text."""
        text = text.strip()
        if text in enums or text in TsTypes.PRIMITIVES:
            return text, ""
        if text.startswith("quantity<"):
            return "float", ""
        outer, opened, inner = text.partition("<")
        if opened and inner.endswith(">") and outer in ("list", "set", "map"):
            inner = inner[:-1].strip()
            if outer != "map":
                return outer, inner
            key, value = PyTypes.split(inner)
            if key in enums or TsTypes.PRIMITIVES.get(key) == "string":
                return outer, value
        raise ValueError(f"no TypeScript type for {text}")
