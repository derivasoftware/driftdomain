"""How a dd name is written in the generated code: the one place that decides it, for every face."""
from __future__ import annotations

import json
import re


class Names:
    """The spelling of the names a domain writes. A concept has one name in every face (C++, C, Python and TypeScript): its
    own in the .dd, letter by letter, without its modules and with - as _; a word one of the languages keeps for itself
    takes a _ at its end in all of them. `ident` is for the generator's own names, which no face shows."""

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

    # what C, Python and JavaScript keep for themselves besides C++, and what their objects cannot be without
    WORDS = KEYWORDS | {
        "restrict", "linux", "unix",  # GNU's C++ makes the last two macros
        "False", "None", "True", "as", "async", "await", "def", "del", "elif", "except", "finally", "from", "global", "import", "in",
        "is", "lambda", "nonlocal", "pass", "raise", "with", "yield",
        "mro",  # no value of a Python enum may be called so
        "arguments", "debugger", "eval", "extends", "function", "implements", "instanceof", "interface", "let", "null", "package",
        "super", "typeof", "undefined", "var",
        "constructor", "hasOwnProperty", "isPrototypeOf", "propertyIsEnumerable", "toLocaleString", "toString", "valueOf",
    }
    # what an entity or an enum cannot be called besides: the faces' own classes, what the generated files name, TypeScript's types
    TYPES = WORDS | {
        "Entity", "Finding", "Refs", "Store", "_entity",
        "Object", "dd", "drift", "std", "text",  # text(value) writes an enum's value
        "any", "bigint", "boolean", "never", "number", "object", "string", "symbol", "unknown",
    }

    @staticmethod
    def member(name: str) -> str:
        """An attribute's, a ref's, an inverse's or an enum's value's name in every face: placed-by -> placed_by."""
        return Names._spelt(name, Names.WORDS)

    @staticmethod
    def type(name: str) -> str:
        """An entity's or an enum's name in every face, its modules left out: orders.order-line -> order_line."""
        return Names._spelt(name.rsplit(".", 1)[-1], Names.TYPES)

    @staticmethod
    def alike(name: str) -> str:
        """What two names that would be one share, whatever words are kept: class and class_, order-line and order_line."""
        return Names.plain(name).rstrip("_")

    @staticmethod
    def plain(name: str) -> str:
        """The name with _ for what is no letter nor digit, whatever words are kept."""
        return re.sub(r"[^A-Za-z0-9_]", "_", name)

    @staticmethod
    def _spelt(name: str, kept: frozenset[str]) -> str:
        out = Names.plain(name)
        if out[0].isdigit():
            out = "_" + out
        return out + "_" if out in kept or re.fullmatch(r"_.*_", out) else out  # _a_ is Python's own

    @staticmethod
    def pascal(name: str) -> str:
        """A name of a host's code made of a dd one (dsgenerator): delivery-round -> DeliveryRound."""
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
