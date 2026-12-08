"""A loaded dd-ir/0 document, resolved for generation: every kind qualified, its descent, its attributes, refs and
rules as the instances of that kind carry them (inherited, from traits, its own)."""
from __future__ import annotations

import json
import re
from dataclasses import dataclass, field
from pathlib import Path

BASES = {"static", "dynamic", "logic", "view", "finding"}
CPP_KEYWORDS = {
    "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class", "const", "continue",
    "default", "delete", "do", "double", "else", "enum", "explicit", "export", "extern", "false", "float", "for",
    "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "not", "operator", "or", "private",
    "protected", "public", "register", "return", "short", "signed", "sizeof", "static", "struct", "switch", "template",
    "this", "throw", "true", "try", "typedef", "typename", "union", "unsigned", "using", "virtual", "void", "volatile",
    "while", "xor", "NULL", "assert", "errno",
}


def pascal(name: str) -> str:
    """A C++ and Python type name for a dd name: theme -> Theme."""
    return "".join(part[:1].upper() + part[1:] for part in re.split(r"[^A-Za-z0-9]+", name) if part)


def ident(name: str) -> str:
    """A C++ identifier for a dd name: dashes become underscores; a keyword gains a trailing underscore."""
    out = re.sub(r"[^A-Za-z0-9_]", "_", name)
    if out[0].isdigit():
        out = "_" + out
    return out + "_" if out in CPP_KEYWORDS else out


@dataclass
class Enum:
    domain: str
    name: str
    values: list[str]

    @property
    def cpp(self) -> str:
        return f"::{ident(self.domain)}::{pascal(self.name)}"


@dataclass
class Rule:
    """A rule as an instance runs it: its code, its domain (for {name}) and where it was declared."""

    code: str
    severity: str
    expr: dict
    message: str | None
    label: str  # for "{name} breaks {rule}"
    domain: str


@dataclass
class Attribute:
    name: str
    type: object  # a type string, or {"enum": name}
    optional: bool
    default: object
    has_default: bool
    enum: Enum | None
    owner: str  # the qualified kind (or trait) that declares it

    @property
    def type_text(self) -> str:
        return self.enum.name if self.enum else str(self.type)


@dataclass
class Ref:
    name: str
    target: str  # qualified kind
    min: int
    max: int | None
    base: str
    inverse: str | None
    owner: str  # the qualified kind that declares it
    layer: str | None = None  # the layer that adds it: kept in the store, not in the entity's struct

    @property
    def table(self) -> str:
        return "rel_" + ident(self.owner.replace(":", "_")) + "_" + ident(self.name)


@dataclass
class Kind:
    qname: str
    domain: str
    name: str
    parent: str | None  # qualified kind, or None for a base
    name_pattern: str | None
    own_attributes: list[Attribute] = field(default_factory=list)  # its own and its traits', in its struct
    own_refs: list[Ref] = field(default_factory=list)
    own_rules: list[Rule] = field(default_factory=list)  # entity, trait, attribute and ref rules declared here
    transitions: list[tuple[str, set]] = field(default_factory=list)
    enums: list[Enum] = field(default_factory=list)  # the trait enums its struct needs

    @property
    def cpp(self) -> str:
        return f"::{ident(self.domain)}::{pascal(self.name)}"

    @property
    def id(self) -> str:
        return "K_" + ident(self.qname.replace(":", "_"))


class Model:
    def __init__(self, doc: dict):
        if doc.get("ir") != "dd-ir/0":
            raise ValueError("not a dd-ir/0 document")
        self.doc = doc
        self.traits = {t["name"]: t for t in doc.get("traits", [])}
        self.enums: dict[tuple[str, str], Enum] = {}
        self.kinds: dict[str, Kind] = {}
        self.checks: list[tuple[str, dict]] = []
        self.domains = [d["name"] for d in doc["domains"]]
        for d in doc["domains"]:
            for t in d.get("traits", []):
                self.traits[t["name"]] = t
        for d in doc["domains"]:
            for e in d.get("enums", []):
                self.enums[(d["name"], e["name"])] = Enum(d["name"], e["name"], list(e["values"]))
        for d in doc["domains"]:
            for e in d["entities"]:
                self._kind(d["name"], e)
            for c in d.get("checks", []):
                self.checks.append((d["name"], c))
        for layer in doc.get("layers", []):
            for rel in layer.get("relations", []):
                source = rel["from"]["entity"]
                if source not in self.kinds:
                    continue  # a layer over a domain not loaded adds nothing
                self.kinds[source].own_refs.append(Ref(rel["name"], rel["to"]["entity"], 0,
                                                       None if rel["to"].get("many", True) else 1, rel["base"], None,
                                                       source, layer["name"]))
        self.order = self._order()

    # ---- resolution ----------------------------------------------------------------------------------------------
    def qualify(self, domain: str, name: str) -> str:
        return name if ":" in name else f"{domain}:{name}"

    def _enum(self, domain: str, name: str, trait_enums: dict[str, Enum]) -> Enum:
        if name in trait_enums:
            return trait_enums[name]
        if (domain, name) in self.enums:
            return self.enums[(domain, name)]
        raise ValueError(f"enum {name} is declared nowhere in {domain}")

    def _attribute(self, domain: str, a: dict, owner: str, trait_enums: dict[str, Enum]) -> Attribute:
        t = a["type"]
        enum = self._enum(domain, t["enum"], trait_enums) if isinstance(t, dict) else None
        return Attribute(a["name"], t, bool(a.get("optional")), a.get("default"), "default" in a, enum, owner)

    def _rule(self, r: dict, label_owner: str, domain: str, rule_name: str | None = None) -> Rule:
        name = r.get("name") or rule_name or "rule"
        code = r.get("code") or f"{r['severity'][0].upper()}-{label_owner.upper()}-{name.upper()}"
        return Rule(code, r["severity"], r["expr"], r.get("message"), name, domain)

    def _kind(self, domain: str, e: dict) -> None:
        qname = f"{domain}:{e['name']}"
        parent = None if e["parent"] in BASES else self.qualify(domain, e["parent"])
        k = Kind(qname, domain, e["name"], parent, e.get("name_pattern"))
        for tname in e.get("traits", []):
            t = self.traits[tname]
            tenums = {x["name"]: Enum(domain, x["name"], list(x["values"])) for x in t.get("enums", [])}
            for en in tenums.values():
                if (domain, en.name) not in self.enums:
                    self.enums[(domain, en.name)] = en
                    k.enums.append(en)
            for a in t.get("attributes", []):
                k.own_attributes.append(self._attribute(domain, a, qname, tenums))
                for r in a.get("rules", []):
                    k.own_rules.append(self._rule(r, tname, domain))
            for r in t.get("rules", []):
                k.own_rules.append(self._rule(r, tname, domain))
            for tr in t.get("transitions", []):
                k.transitions.append((tr["attribute"], {tuple(x) for x in tr["edges"]}))
        for a in e.get("attributes", []):
            k.own_attributes.append(self._attribute(domain, a, qname, {}))
            for r in a.get("rules", []):
                k.own_rules.append(self._rule(r, e["name"], domain))
        for r in e.get("refs", []):
            target = r["target"] if isinstance(r["target"], str) else "|".join(r["target"])
            target = "|".join(self.qualify(domain, x.strip()) for x in target.split("|"))
            k.own_refs.append(Ref(r["name"], target, int(r["min"]),
                                  None if r.get("max") is None else int(r["max"]), r["base"], r.get("inverse"), qname))
            for rr in r.get("rules", []):
                k.own_rules.append(self._rule(rr, e["name"], domain))
        for r in e.get("rules", []):
            k.own_rules.append(self._rule(r, e["name"], domain))
        self.kinds[qname] = k

    def _order(self) -> list[Kind]:
        """Every kind, bases before what descends from them, otherwise in declaration order."""
        out, seen = [], set()

        def visit(q):
            if q in seen:
                return
            seen.add(q)
            p = self.kinds[q].parent
            if p:
                visit(p)
            out.append(self.kinds[q])

        for q in self.kinds:
            visit(q)
        return out

    # ---- what an instance of a kind carries ----------------------------------------------------------------------
    def chain(self, kind: Kind) -> list[Kind]:
        """The kind and its ancestors, the root first."""
        out = []
        k = kind
        while k:
            out.insert(0, k)
            k = self.kinds.get(k.parent) if k.parent else None
        return out

    def attributes(self, kind: Kind) -> list[Attribute]:
        return [a for k in self.chain(kind) for a in k.own_attributes]

    def refs(self, kind: Kind) -> list[Ref]:
        return [r for k in self.chain(kind) for r in k.own_refs]

    def rules(self, kind: Kind) -> list[Rule]:
        return [r for k in self.chain(kind) for r in k.own_rules]

    def transitions(self, kind: Kind) -> list[tuple[str, set]]:
        return [t for k in self.chain(kind) for t in k.transitions]

    def pattern(self, kind: Kind) -> str | None:
        for k in reversed(self.chain(kind)):
            if k.name_pattern:
                return k.name_pattern
        return None

    def descends(self, kind: str, ancestor: str) -> bool:
        k = self.kinds.get(kind)
        while k:
            if k.qname == ancestor:
                return True
            k = self.kinds.get(k.parent) if k.parent else None
        return False

    def concrete(self, ancestor: str) -> list[Kind]:
        """Every kind that is the ancestor or descends from it; a ref's target may name several, joined by |."""
        targets = [a.strip() for a in ancestor.split("|")]
        return [k for k in self.order if any(self.descends(k.qname, a) for a in targets)]

    def inverse(self, kind: str, name: str) -> Ref | None:
        """The ref whose inverse is `name` and whose target (one of them) is `kind` or one of its ancestors."""
        for k in self.order:
            for r in k.own_refs:
                if r.inverse == name and any(self.descends(kind, a.strip()) for a in r.target.split("|")):
                    return r
        return None

    def ref(self, kind: str, name: str) -> Ref | None:
        for r in self.refs(self.kinds[kind]):
            if r.name == name:
                return r
        return None

    def attribute(self, kind: str, name: str) -> Attribute | None:
        for a in self.attributes(self.kinds[kind]):
            if a.name == name:
                return a
        return None


def load(path: Path) -> Model:
    return Model(json.loads(path.read_text(encoding="utf-8")))
