"""A domain's Python module over its C layer (DS-1364): the tables the runtime drift::dd::python makes its classes from,
and the module's types for editors and type checkers."""
from __future__ import annotations

import json
import keyword
import re

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.clayer import CLayer
from driftdomain.ir.edits import Edits
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.kind import Kind
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names
from driftdomain.ir.pytypes import PyTypes
from driftdomain.ir.ref import Ref


class PyFace:
    """dd_python.cpp and <module>.pyi. The classes, their methods and how a value crosses are the runtime's, the same for
    every domain; what a domain adds is its tables: a class per kind with its members' names and numbers, and its enums."""

    # what the stub says of Python's and of its own, which a domain may name something as too (int, bool and float it may not)
    BUILTINS = ("bytes", "dict", "frozenset", "list", "object", "property", "str", "tuple", "type")
    CLASSES = ("Entity", "Finding", "Refs", "Store")
    # what the runtime calls of the C layer: its name there and in the layer, after the prefix
    CALLS = (("open", "open"), ("close", "close"), ("error", "error"), ("copy", "copy"), ("writes", "writes"), ("load", "load"),
             ("loadValue", "load_value"), ("createWith", "create_with"), ("destroy", "delete"),
             ("find", "find"), ("next", "next"), ("kindOf", "kind_of"), ("nameOf", "name_of"), ("get", "get"),
             ("set", "set"), ("unset", "unset"), ("add", "add"), ("addName", "add_name"), ("remove", "remove"),
             ("removeName", "remove_name"), ("clear", "clear"), ("targets", "targets"), ("sources", "sources"),
             ("check", "check"), ("findingAt", "finding_at"), ("findingsJson", "findings_json"),
             ("save", "save"), ("restore", "restore"))
    FORMS = {"int": "Int", "float": "Float", "bool": "Bool", "text": "Text", "date": "Text", "duration": "Text"}

    def __init__(self, layer: CLayer, module: str):
        if not module.isidentifier() or keyword.iskeyword(module):
            raise ValueError(f"{module} is no name a Python module can be imported by")
        self.layer: CLayer = layer
        self.model: Model = layer.model
        self.module: str = module
        self.classes: dict[str, str] = {k.qname: k.type_name for k in self.model.order}
        self.enums: dict[str, Enumeration] = self.used_enums()
        named = {*self.classes.values(), *self.enums}
        members = {n for k in self.model.order for n, _ in self.members(k)}
        self.builtins: dict[str, str] = {n: f"_b_{n}" for n in self.BUILTINS if n in named | members}
        self.hidden: dict[str, str] = {n: f"_t_{n}" for n in (*self.CLASSES, *sorted(named)) if n in members}

    def files(self) -> dict[str, str]:
        """The face's two files, by name."""
        return {"dd_python.cpp": self.source(), f"{self.module}.pyi": self.types()}

    # ---- names -----------------------------------------------------------------------------------------------------
    def used_enums(self) -> dict[str, Enumeration]:
        """The enums the kinds' attributes take their values from, by name."""
        return {a.closed.type_name: a.closed for k in self.model.order for a in k.own_attributes if a.closed}

    # ---- a kind's members ------------------------------------------------------------------------------------------
    def inverses(self, k: Kind) -> set[str]:
        """The inverses of the refs that name the kind, or a base of it."""
        return {r.inverse for r in self.model.refs_naming(k) if r.inverse}

    def members(self, k: Kind) -> list[tuple[str, object]]:
        """The kind's own members, by Python name: its attributes, its refs and the inverses its base does not have."""
        base = self.inverses(self.model.kinds[k.parent]) if k.parent in self.model.kinds else set()
        own: list[tuple[str, object]] = [(Names.member(m.name), m) for m in (*k.own_attributes, *k.own_refs)]
        return own + [(Names.member(i), i) for i in sorted(self.inverses(k) - base)]

    @classmethod
    def form(cls, a: Attribute) -> str:
        """How its value crosses: a scalar by its type, a collection by its shape."""
        t = str(a.type_text).strip()
        if a.enum:
            return "Text"
        for shape in ("list", "set", "map"):
            if t.startswith(shape + "<"):
                return shape.capitalize()
        if t.startswith("quantity<"):
            return "Float"
        if t not in cls.FORMS:
            raise ValueError(f"no Python value for {t}")
        return cls.FORMS[t]

    def slots(self, k: Kind) -> dict[str, int]:
        """Where an object of the kind keeps what it read of each attribute, its base's before its own; 0 is its name's."""
        every = [a.name for c in self.model.chain(k) for a in c.own_attributes]
        return {name: i for i, name in enumerate(every, 1)}

    def row(self, name: str, m: object, slots: dict[str, int]) -> str:
        """A member as the runtime's table lists it."""
        keys = self.model.keys
        if isinstance(m, Attribute):
            words = next((i for i, e in enumerate(self.enums.values()) if m.closed and e.type_name == m.closed.type_name), -1)
            return f'{{"{name}", Form::{self.form(m)}, {keys[m.name] + 1}, {str(m.has_default).lower()}, {words}, {slots[m.name]}}}'
        if isinstance(m, Ref):
            return f'{{"{name}", Form::{"One" if m.max == 1 else "Many"}, {keys[m.name] + 1}}}'
        return f'{{"{name}", Form::Inverse, {list(Edits.inverses(self.model)).index(m) + 1}}}'

    def source(self) -> str:
        """The domain's tables, and the module made of them."""
        place = {k.qname: i for i, k in enumerate(self.model.order)}
        kinds = "\n".join(
            f'      {{"{self.module}.{self.classes[k.qname]}", {place.get(k.parent, -1)}, "{k.qname}", '
            f'{{{", ".join(self.row(n, m, self.slots(k)) for n, m in self.members(k))}}}, {len(self.slots(k)) + 1}}},' for k in self.model.order)
        enums = "\n".join(
            f'      {{"{name}", {{{", ".join("{" + json.dumps(Names.member(v)) + ", " + json.dumps(v, ensure_ascii=False) + "}" for v in e.values)}}}}},'
            for name, e in self.enums.items())
        calls = "\n".join(f"  static constexpr auto {name} = &{{p}}_{of};" for name, of in self.CALLS)
        return self.layer.spelled(f"""// the Python module of {', '.join(self.model.domains)}, over its C layer
#include "drift/dd/python/Module.hpp"

#include "{{p}}.h"

struct Layer {{
  using Store = {{p}}_store;
  using Text = {{p}}_text;
  using Value = {{p}}_value;
  using Finding = {{p}}_finding;
  using Form = drift::dd::python::MemberSpec::Form;

{calls}

  static constexpr const char* kName = "{self.module}";
  static constexpr const char* kDoc = "The domain {', '.join(self.model.domains)}, its entities held and checked in C++.";
  static constexpr const char* kDomain = "{self.model.fingerprint}";
  static constexpr const char* kStore = "{self.module}.Store";
  static constexpr const char* kEntity = "{self.module}.Entity";
  static constexpr const char* kFinding = "{self.module}.Finding";
  static constexpr const char* kRefs = "{self.module}.Refs";

  static const std::vector<drift::dd::python::KindSpec>& kinds() {{
    static const std::vector<drift::dd::python::KindSpec> all{{
{kinds}
    }};
    return all;
  }}
  static const std::vector<drift::dd::python::EnumSpec>& enums() {{
    static const std::vector<drift::dd::python::EnumSpec> all{{
{enums}
    }};
    return all;
  }}
}};

PyMODINIT_FUNC PyInit_{self.module}(void) {{ return drift::dd::python::Module<Layer>::init(); }}
""")

    # ---- the types -------------------------------------------------------------------------------------------------
    def value(self, a: Attribute, written: bool) -> str:
        """An attribute's annotation, as it is read or as it is written."""
        enum = self.seen(a.closed.type_name) if a.closed else None
        form = self.form(a)
        if form in ("List", "Set"):
            if enum and written:
                return self.given(form, enum)
            return self.collected(form, enum or self.nested(str(a.type_text).strip()[len(form) + 1:-1]), written)
        if form == "Map":
            return self.nested(str(a.type_text))
        scalar = enum or self.builtin(PyTypes.element(str(a.type_text)))
        return f"{scalar} | {self.builtin('str')}" if enum and written else scalar

    def builtin(self, text: str) -> str:
        """A text that names Python's types, each a name of the domain hides by its alias."""
        return re.sub(r"(?<![\w.])[a-z]+\b", lambda m: self.builtins.get(m[0], m[0]), text)

    def seen(self, name: str) -> str:
        """A class of the module, by its alias when a member has its name: in a class's body the member hides it."""
        return self.hidden.get(name, name)

    def aliases(self) -> str:
        """The names hidden, each under one no domain has."""
        builtins = "".join(f"from builtins import {n} as {a}\n" for n, a in self.builtins.items())
        own = "".join(f"{a}: _TypeAlias = {n}\n" for n, a in self.hidden.items())
        return builtins + ("from typing import TypeAlias as _TypeAlias\n" + own if own else "")

    def given(self, form: str, enum: str) -> str:
        """A list or a set of an enum's values as it is written: a member may be its text, as an enum's own attribute takes it."""
        text, held, fixed = (self.builtin(t) for t in ("str", "list", "tuple"))
        return f"_Iterable[{enum} | {text}]" if form == "Set" else f"{held}[{enum}] | {held}[{text}] | {fixed}[{enum} | {text}, ...]"

    def collected(self, form: str, held: str, written: bool) -> str:
        """A list's or a set's annotation: read as what cannot be changed, written from any of its like."""
        if form == "Set":
            return f"_Iterable[{held}]" if written else f"{self.builtin('frozenset')}[{held}]"
        taken = f"{self.builtin('tuple')}[{held}, ...]"
        return f"{self.builtin('list')}[{held}] | {taken}" if written else taken

    def nested(self, text: str) -> str:
        """The annotation of a type inside a collection, as it is read."""
        text = text.strip()
        for shape in ("list<", "set<"):
            if text.startswith(shape):
                return f"{self.builtin('tuple')}[{self.nested(text[len(shape):-1])}, ...]"
        if text.startswith("map<"):
            return "_Mapping[" + ", ".join(self.nested(t) for t in PyTypes.split(text[4:-1])) + "]"
        return self.builtin(PyTypes.PRIMITIVES.get(text, "float" if text.startswith("quantity<") else "str"))

    def target(self, qualified: str) -> str:
        """The classes a ref takes, or an inverse gives."""
        named = [self.seen(self.classes[t]) for t in qualified.split("|") if t in self.classes]
        return " | ".join(named) or self.seen("Entity")

    def annotated(self, name: str, m: object) -> tuple[str, str | None]:
        """A member's annotation as it is read, and as it is written: None when it is not."""
        if isinstance(m, Attribute):
            none = "" if m.has_default else " | None"
            return self.value(m, False) + none, self.value(m, True) + none
        if isinstance(m, Ref):
            target = self.target(m.target)
            return (f"{target} | None", f"{target} | {self.builtin('str')} | None") if m.max == 1 else (f"{self.seen('Refs')}[{target}]", f"_Iterable[{target}]")
        owners = dict.fromkeys(self.seen(self.classes[r.owner]) for r in Edits.inverses(self.model)[m] if r.owner in self.classes)
        return f"{self.builtin('tuple')}[{' | '.join(owners) or self.seen('Entity')}, ...]", None

    def types(self) -> str:
        """The module's stub."""
        out = [self.aliases() + self.builtin(self.STUB)]
        for name, e in self.enums.items():
            out.append(f"class {name}({self.builtin('str')}, _Enum):\n" + "\n".join(f"    {Names.member(v)} = {json.dumps(v, ensure_ascii=False)}" for v in e.values))
        for k in self.model.order:
            lines = [f"class {self.classes[k.qname]}({self.classes.get(k.parent, 'Entity')}):"]
            every = [(n, m) for base in self.model.chain(k) for n, m in self.members(base)]
            if not k.abstract:
                given = [f"{n}: {w} = ..." for n, m in dict(every).items() if (w := self.annotated(n, m)[1])]
                lines.append(f"    def __new__(cls, _store: {self.seen('Store')}, _name: {self.builtin('str')}, /{', *, ' if given else ''}{', '.join(given)}) -> _Self: ...")
            for n, m in self.members(k):
                read, write = self.annotated(n, m)
                apart = "  # type: ignore[override]" if n == "name" else ""  # the domain's own, over Entity's
                lines.append(f"    @{self.builtin('property')}{apart}\n    def {n}(self) -> {read}: ...")
                if write:
                    lines.append(f"    @{n}.setter\n    def {n}(self, value: {write}) -> None: ...")
                    lines.append(f"    @{n}.deleter\n    def {n}(self) -> None: ...")
            out.append("\n".join(lines) if len(lines) > 1 else lines[0] + " ...")
        return "\n\n".join(out) + "\n"

    # what it imports is named apart: a domain may have a kind called Enum, as dd's own does
    STUB = '''from collections.abc import Iterable as _Iterable, Iterator as _Iterator, Mapping as _Mapping
from enum import Enum as _Enum
from typing import Any as _Any, Generic as _Generic, NamedTuple as _NamedTuple, TypeVar as _TypeVar, overload as _overload

from typing_extensions import Self as _Self

_E = _TypeVar("_E", bound="Entity")

class Entity:
    @property
    def name(self) -> str: ...

class Refs(_Generic[_E]):
    def add(self, target: _E | str, /) -> None: ...
    def remove(self, target: _E | str, /) -> None: ...
    def clear(self) -> None: ...
    def __len__(self) -> int: ...
    def __getitem__(self, at: int, /) -> _E: ...
    def __iter__(self) -> _Iterator[_E]: ...

class Finding(_NamedTuple):
    code: str
    severity: str
    message: str
    entity: Entity | None
    subject: str
    file: str | None
    line: int | None
    fails: bool
    apart: bool

__domain__: str

class Store:
    def __new__(cls) -> _Self: ...
    def load(self, document: str | bytes | dict[str, _Any], /) -> None: ...
    def find(self, kind: type[_E], name: str, /) -> _E | None: ...
    @_overload
    def entities(self) -> list[Entity]: ...
    @_overload
    def entities(self, kind: type[_E], /) -> list[_E]: ...
    def delete(self, entity: Entity, /) -> None: ...
    def check(self) -> list[Finding]: ...
    def findings_json(self) -> str: ...
    def __copy__(self) -> _Self: ...
    def __deepcopy__(self, memo: object, /) -> _Self: ...'''
