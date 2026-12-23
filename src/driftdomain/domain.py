"""The domain read from `ds export`: enums and dataclasses, in source order."""
from __future__ import annotations

import json
import os
import shutil
import subprocess
from dataclasses import dataclass, field
from pathlib import Path

from driftdomain.streams import Streams


@dataclass
class Type:
    """A field type: a name and its template arguments (optional<Location>, tuple<str>)."""

    name: str
    args: list[Type] = field(default_factory=list)

    @staticmethod
    def parse(text: str) -> Type:
        text = text.strip()
        if "<" not in text:
            return Type(text.split("::")[-1])
        head, rest = text.split("<", 1)
        inner, depth, cur, args = rest[:-1], 0, "", []
        for ch in inner + ",":
            if ch == "<":
                depth += 1
            elif ch == ">":
                depth -= 1
            if ch == "," and depth == 0:
                args.append(Type.parse(cur))
                cur = ""
            else:
                cur += ch
        return Type(head.strip().split("::")[-1], args)

    def __str__(self) -> str:
        return self.name + (f"<{', '.join(map(str, self.args))}>" if self.args else "")


CONTAINERS = {"list", "tuple", "frozenset", "set"}


@dataclass
class Field:
    name: str
    type: Type
    default: str | None
    contracts: list[str]
    private: bool
    line: int

    @property
    def optional(self) -> bool:
        return self.type.name == "optional"

    @property
    def required(self) -> bool:
        """Pydantic's rule as the domain writes it: no default, not optional, not a container."""
        return self.default is None and not self.optional and self.type.name not in CONTAINERS and not self.private


@dataclass
class Method:
    name: str
    returns: Type | None
    line: int


@dataclass
class Enum:
    name: str
    values: list[str]
    line: int


@dataclass
class Dataclass:
    name: str
    base: str | None
    fields: list[Field]
    methods: list[Method]
    line: int


@dataclass
class Domain:
    enums: list[Enum]
    classes: list[Dataclass]

    def by_name(self, name: str) -> Dataclass | None:
        return next((c for c in self.classes if c.name == name), None)

    def all_fields(self, cls: Dataclass) -> list[Field]:
        """The fields of a class, its base's first, as Pydantic orders them. A field the class
        redeclares keeps its base's place and takes the redeclaration (its default, its contracts)."""
        base = self.by_name(cls.base) if cls.base else None
        out = list(self.all_fields(base)) if base else []
        names = [f.name for f in out]
        for f in cls.fields:
            if f.name in names:
                out[names.index(f.name)] = f
            else:
                out.append(f)
        return out

    def own_fields(self, cls: Dataclass) -> list[Field]:
        """The fields the class adds: a redeclaration of a base's field is no new member."""
        base = self.by_name(cls.base) if cls.base else None
        inherited = {f.name for f in self.all_fields(base)} if base else set()
        return [f for f in cls.fields if f.name not in inherited]

    def ordered(self) -> list[Dataclass]:
        """The classes in an order C++ can define them: bases and field types first."""
        done: list[Dataclass] = []

        def deps(c: Dataclass) -> list[str]:
            out = [c.base] if c.base else []

            def walk(t: Type) -> None:
                if t.name != "list":  # a vector of an incomplete type is fine in a member function's return
                    if self.by_name(t.name):
                        out.append(t.name)
                    for a in t.args:
                        walk(a)

            for f in c.fields:
                walk(f.type)
            return out

        def visit(c: Dataclass, stack: set[str]) -> None:
            if c in done or c.name in stack:
                return
            for d in deps(c):
                dep = self.by_name(d)
                if dep:
                    visit(dep, stack | {c.name})
            done.append(c)

        for c in sorted(self.classes, key=lambda c: c.line):
            visit(c, set())
        return done


def _line(e: dict) -> int:
    return int((e.get("location") or {}).get("line", 0))


def load(export: dict, scope: str) -> Domain:
    """The enums and dataclasses declared under `scope` (pkg@module)."""
    prefix = scope + "::"
    ents = [e for e in export["entities"] if e["id"].startswith(prefix) and not e.get("expected")]
    bases = {r["from"]: r["to"].rsplit("::", 1)[-1] for r in export["relations"] if r["kind"] == "inherits"}
    enums = [
        Enum(e["name"], [v.strip() for v in e["fields"].get("values", "").split(",") if v.strip()], _line(e))
        for e in ents
        if e["kind"] == "enum"
    ]
    classes = []
    for c in ents:
        if c["kind"] != "class" or "dataclass" not in c.get("flags", []):
            continue
        members = [e for e in ents if e.get("scope") == c["id"]]
        fields = [
            Field(
                m["name"],
                Type.parse(m["fields"]["type"]),
                m["fields"].get("default"),
                [v for k, v in sorted(m["fields"].items()) if k.startswith("contract.")],
                m["fields"].get("visibility") == "-",
                _line(m),
            )
            for m in members
            if m["kind"] == "attribute"
        ]
        methods = [
            Method(m["name"], Type.parse(m["fields"]["returns"]) if m["fields"].get("returns") else None, _line(m))
            for m in members
            if m["kind"] == "method"
        ]
        classes.append(
            Dataclass(c["name"], bases.get(c["id"]), sorted(fields, key=lambda f: f.line), sorted(methods, key=lambda m: m.line), _line(c))
        )
    return Domain(sorted(enums, key=lambda e: e.line), sorted(classes, key=lambda c: c.line))


def export(design: Path) -> dict:
    """`ds export` of a DriftSpec workspace (DS_BIN, else ds on the PATH)."""
    ds = os.environ.get("DS_BIN") or shutil.which("ds") or "ds"
    out = subprocess.run([ds, "export", str(design)], capture_output=True, encoding="utf-8", check=True, env=Streams.child())
    return json.loads(out.stdout)
