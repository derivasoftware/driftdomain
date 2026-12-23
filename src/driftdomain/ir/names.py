"""How a dd name is written in the generated C++."""
from __future__ import annotations

import json
import re


class Names:
    """The C++ spelling of the names and texts a domain writes."""

    KEYWORDS = frozenset({
        "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class", "const",
        "continue", "default", "delete", "do", "double", "else", "enum", "explicit", "export", "extern", "false",
        "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "not",
        "operator", "or", "private", "protected", "public", "register", "return", "short", "signed", "sizeof",
        "static", "struct", "switch", "template", "this", "throw", "true", "try", "typedef", "typename", "union",
        "unsigned", "using", "virtual", "void", "volatile", "while", "xor", "NULL", "assert", "errno",
        # C++11 and later, and the alternative spellings (DS-1376: concept)
        "and_eq", "bitand", "bitor", "char16_t", "char32_t", "char8_t", "co_await", "co_return", "co_yield", "compl",
        "concept", "const_cast", "consteval", "constexpr", "constinit", "decltype", "dynamic_cast", "noexcept", "not_eq",
        "nullptr", "or_eq", "reinterpret_cast", "requires", "static_assert", "static_cast", "thread_local", "typeid",
        "wchar_t", "xor_eq",
    })

    @staticmethod
    def pascal(name: str) -> str:
        """A type name for a dd name: delivery-round -> DeliveryRound."""
        return "".join(part[:1].upper() + part[1:] for part in re.split(r"[^A-Za-z0-9]+", name) if part)

    @staticmethod
    def ident(name: str) -> str:
        """A C++ identifier for a dd name: dashes become underscores; a keyword gains a trailing underscore."""
        out = re.sub(r"[^A-Za-z0-9_]", "_", name)
        if out[0].isdigit():
            out = "_" + out
        return out + "_" if out in Names.KEYWORDS else out

    @staticmethod
    def string(text: str) -> str:
        """A C++ std::string expression holding the text."""
        return "std::string(" + json.dumps(text, ensure_ascii=False) + ")"
