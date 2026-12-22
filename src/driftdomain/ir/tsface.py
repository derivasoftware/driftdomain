"""A domain's TypeScript face: a JavaScript module over its C layer built as WebAssembly, and its types (DS-1367)."""
from __future__ import annotations

import json
import re

from driftdomain.installed import Installed
from driftdomain.ir.attribute import Attribute
from driftdomain.ir.edits import Edits
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.kind import Kind
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names
from driftdomain.ir.ref import Ref
from driftdomain.ir.tstypes import TsTypes


class TsFace:
    """<prefix>.js and <prefix>.d.ts, and the module every domain's face shares, dd_face.js, with its types
    (runtime/typescript). The generated module says of each kind only its number in the C layer and its members'; how a
    value crosses is dd_face.js's. A kind of the first domain is named by its bare name, as in the C layer."""

    SHARED = "dd_face"
    # what an entity already has: dd_face.js's Entity and JavaScript's Object
    TAKEN = frozenset({"name", "kind", "store", "constructor", "toString", "toLocaleString", "valueOf", "hasOwnProperty",
                       "isPrototypeOf", "propertyIsEnumerable"})

    def __init__(self, model: Model, prefix: str):
        if prefix == self.SHARED:
            raise ValueError(f"{prefix} is the module every TypeScript face shares: give the domain another prefix")
        self.model: Model = model
        self.prefix: str = prefix
        self.inverses: list[str] = list(Edits.inverses(model))
        self.names: dict[str, str] = self._names()

    def files(self) -> dict[str, str]:
        """The face's files, by name; the module itself, <prefix>.wasm, is the build's."""
        shared = Installed().runtime_typescript()
        return {f"{self.prefix}.js": self.module(), f"{self.prefix}.d.ts": self.types(),
                **{f"{self.SHARED}{end}": (shared / f"{self.SHARED}{end}").read_text(encoding="utf-8") for end in (".js", ".d.ts")}}

    # ---- names -----------------------------------------------------------------------------------------------------
    @property
    def store(self) -> str:
        """The store's class: ShopStore for the prefix shop."""
        return Names.pascal(self.prefix) + "Store"

    @staticmethod
    def member(name: str) -> str:
        """A property for a dd name: placed-by -> placedBy; one an entity already has gains a trailing underscore."""
        head, *rest = [p for p in re.split(r"[^A-Za-z0-9]+", name) if p]
        out = head[:1].lower() + head[1:] + "".join(p[:1].upper() + p[1:] for p in rest)
        return out + "_" if out in TsFace.TAKEN else out

    def _names(self) -> dict[str, str]:
        """The exported name of each kind and enum, by domain:name (an enum's after a #); two spelt alike are refused."""
        main = self.model.domains[0] if self.model.domains else ""
        wanted = [(k.qname, k.domain, Names.pascal(k.name)) for k in self.model.order]
        wanted += [(self._enum_key(e), e.domain, e.type_name) for e in self.model.enums.values()]
        out: dict[str, str] = {}
        spelt = {self.store: "the store"}
        for key, domain, name in wanted:
            out[key] = name = name if domain == main else Names.pascal(domain) + name
            if name[:1].isdigit():
                raise ValueError(f"{key} opens with a digit: no TypeScript name")
            for exported in [name] if "#" in key else [name, f"{name}Fields"]:
                if spelt.setdefault(exported, key) != key:
                    raise ValueError(f"{spelt[exported]} and {key} are both {exported} in the TypeScript face")
        return out

    @staticmethod
    def _enum_key(e: Enumeration) -> str:
        return f"{e.domain}#{e.name}"

    def _enum(self, e: Enumeration) -> str:
        return self.names[self._enum_key(e)]

    def union(self, target: str) -> str:
        """The class of a ref's target, or the union of several; any kind, or one of a domain not loaded, is an Entity."""
        kinds = [self.names.get(t.strip(), "dd.Entity") for t in target.split("|")]
        return "dd.Entity" if "dd.Entity" in kinds else " | ".join(dict.fromkeys(kinds))

    # ---- a kind's own members --------------------------------------------------------------------------------------
    def inherited(self, k: Kind) -> list[Kind]:
        """The kind's ancestors, the root first."""
        return self.model.chain(k)[:-1]

    def own_inverses(self, k: Kind) -> dict[str, list[Ref]]:
        """The inverses the kind has and its parent has not, or has of fewer kinds: each name with every ref it reads."""
        found: dict[str, list[Ref]] = {}
        for r in self.model.refs_naming(k):
            found.setdefault(r.inverse, []).append(r)
        if k.parent in self.model.kinds:
            had: dict[str, int] = {}
            for r in self.model.refs_naming(self.model.kinds[k.parent]):
                had[r.inverse] = had.get(r.inverse, 0) + 1
            found = {n: refs for n, refs in found.items() if len(refs) != had.get(n)}
        return found

    def own_members(self, k: Kind) -> dict[str, tuple[str, Attribute | Ref | list[Ref]]]:
        """The kind's own members by property: the dd name and what declares it. A ref named as an attribute of the kind is
        <name>Ref; any other two spelt alike are refused."""
        out: dict[str, tuple[str, Attribute | Ref | list[Ref]]] = {}
        attributes = {a.name for a in self.model.attributes(k)}
        for name, what in [*((a.name, a) for a in k.own_attributes), *((r.name, r) for r in k.own_refs), *self.own_inverses(k).items()]:
            member = self.member(f"{name}-ref" if isinstance(what, Ref) and name in attributes else name)
            if member in out:
                raise ValueError(f"{k.qname}: {out[member][0]} and {name} are both {member} in the TypeScript face")
            out[member] = (name, what)
        return out

    def members(self, k: Kind) -> dict[str, tuple[str, Attribute | Ref | list[Ref]]]:
        """The kind's own members, one spelt as an ancestor's refused."""
        out = self.own_members(k)
        for ancestor in self.inherited(k):
            for member, (name, what) in self.own_members(ancestor).items():
                again = out.get(member)  # an inverse read from more kinds than its parent's is the same one, wider
                if again and not (isinstance(what, list) and isinstance(again[1], list) and name == again[0]):
                    raise ValueError(f"{k.qname}: {name} of {ancestor.qname} and its own {again[0]} are both {member} in the TypeScript face")
        return out

    # ---- the module ------------------------------------------------------------------------------------------------
    def access(self, name: str, what: Attribute | Ref | list[Ref]) -> str:
        """How the module reads and writes a member: by its number in the C layer."""
        if isinstance(what, list):
            return f"dd.inverse({self.inverses.index(name) + 1})"
        number = self.model.key(name) + 1
        if isinstance(what, Ref):
            return f"dd.{'one' if what.max == 1 else 'many'}({number})"
        return f"dd.field({number}, {TsTypes.crossing(what)})"

    def module(self) -> str:
        """<prefix>.js: each enum's values, each kind's class and the store's."""
        out = [f"// The {', '.join(self.model.domains)} domain in JavaScript, over its C layer built as WebAssembly; its types are beside it.",
               f'import * as dd from "./{self.SHARED}.js";', ""]
        for e in self.model.enums.values():
            out.append(f"export const {self._enum(e)} = Object.freeze({json.dumps(e.values, ensure_ascii=False)});")
        for number, k in enumerate(self.model.order, 1):
            name = self.names[k.qname]
            own = "".join(f"\n  {member}: {self.access(*said)}," for member, said in self.members(k).items())
            out += ["", f"export class {name} extends {self.names.get(k.parent, 'dd.Entity')} {{}}",
                    f"dd.define({name}, {number}, {json.dumps(k.qname)}, {{{own}{chr(10) if own else ''}}});"]
        out += ["", f"export class {self.store} extends dd.Store {{}}",
                f"dd.lists({self.store}, {json.dumps(self.prefix)}, [{', '.join(self.names[k.qname] for k in self.model.order)}]);", ""]
        return "\n".join(out)

    # ---- its types -------------------------------------------------------------------------------------------------
    def property(self, member: str, what: Attribute | Ref | list[Ref]) -> tuple[list[str], str | None]:
        """A member as its class declares it, and as the fields a new entity is given do; None for an inverse, only read."""
        if isinstance(what, list):
            kinds = self.union("|".join(r.owner for r in what))
            return [f"get {member}(): readonly {f'({kinds})' if '|' in kinds else kinds}[];"], None
        if isinstance(what, Attribute):
            gives, takes = (TsTypes(self._enum, given).attribute(what) + " | undefined" for given in (True, False))
        elif what.max == 1:
            gives, takes = f"{self.union(what.target)} | undefined", f"{self.union(what.target)} | string | undefined"
        else:
            gives, takes = f"dd.Refs<{self.union(what.target)}>", f"dd.Items<{self.union(what.target)}> | undefined"
        return [f"get {member}(): {gives};", f"set {member}(value: {takes});"], f"{member}?: {takes};"

    def kind_types(self, k: Kind) -> str:
        """A kind's class and the fields a new entity of it, or of one derived from it, may be given."""
        name, parent = self.names[k.qname], self.names.get(k.parent)
        kinds = " | ".join(json.dumps(c.qname) for c in self.model.concrete(k.qname) if not c.abstract) or "never"
        lines, fields = [], []
        for member, (_, what) in self.members(k).items():
            said, field = self.property(member, what)
            lines += said
            fields += [field] if field else []
        abstract = "abstract " if k.abstract else ""
        body = "".join(f"\n  {line}" for line in [
            f"constructor(store: {self.store}, name: string, fields?: {name}Fields);",
            f"get store(): {self.store};", f"get kind(): {kinds};", *lines])
        given = "".join(f"\n  {line}" for line in fields)
        extends = f" extends {parent}Fields" if parent else ""
        return (f"/** What a new {k.qname} may be given. */\nexport interface {name}Fields{extends} {{{given}{chr(10) if given else ''}}}\n"
                f"export declare {abstract}class {name} extends {parent or 'dd.Entity'} {{{body}\n}}")

    def types(self) -> str:
        """<prefix>.d.ts. A property may be undefined whatever its domain says: a value is checked when check is asked for."""
        out = [f"// The {', '.join(self.model.domains)} domain's types: a class per kind, an enum the union of its values.",
               f'import * as dd from "./{self.SHARED}.js";', ""]
        for e in self.model.enums.values():
            name = self._enum(e)
            out += [f"export declare const {name}: readonly [{', '.join(json.dumps(v, ensure_ascii=False) for v in e.values)}];",
                    f"export type {name} = (typeof {name})[number];"]
        out += [f"\n{self.kind_types(k)}" for k in self.model.order]
        out += ["", f"/** The domain's store: `await {self.store}.open(fetch(\"{self.prefix}.wasm\"))`. */",
                f"export declare class {self.store} extends dd.Store {{\n  protected constructor();\n}}", ""]
        return "\n".join(out)
