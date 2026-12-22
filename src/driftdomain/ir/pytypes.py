"""The Python annotations of a domain's values (DS-1170)."""
from __future__ import annotations


class PyTypes:
    """How the type of one value is written in Python, and how a map's type is read."""

    PRIMITIVES = {"text": "str", "date": "str", "duration": "str", "int": "int", "float": "float", "bool": "bool"}

    @staticmethod
    def element(text: str) -> str:
        """The annotation of a single value's type: a primitive or a quantity."""
        text = text.strip()
        if text.startswith("quantity<"):
            return "float"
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
