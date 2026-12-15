"""MetamodelTables: a module's kinds as the definitions of ds's Metamodel builders (DS-968)."""
from __future__ import annotations

import json

from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.names import Names


class MetamodelTables:
    """The fields every artefact carries (Metamodel::artefact()) and a module's kinds appended to the metamodel's
    (Metamodel::appendArtefacts(k)), in ds's own shapes: its field builders (writtenField, syntax, derived, closed)
    and KindSpec rows, parents as literal lists, a kind that may stand outside any box marked top. A bool attribute is
    a flag of its kind, a map<text, T> the family `<name>.*` or the key the mapping's families gives it, the enum
    `status` FieldType::Status, any other enum a Name closed over its values, and a set<E> of an enum Names closed
    over E's values (DS-1026); a field the domain marks identity is held as one (holdingIdentity). The attribute ds keeps as an entity's name (the mapping's written_name) is no field.
    Every kind at once, in the order the mapping's table gives, is appendKinds (DS-1189)."""

    TYPES = {"text": "Text", "name": "Name", "names": "Names", "params": "Params", "type": "Type", "int": "Number",
             "number": "Number", "patterns": "Patterns", "records": "Records"}  # the domain's types.dd, DS-1026
    ARTEFACT = "common.lifecycle"  # a trait: the kinds that carry it are ds's artefacts (DS-1203)

    def __init__(self, domain: DsDomain):
        self.domain: DsDomain = domain

    @staticmethod
    def q(text: str) -> str:
        return json.dumps(text, ensure_ascii=False)

    def field_type(self, a: dict) -> tuple[str, str, list[str]]:
        """(its name as ds writes it, its FieldType, the closed values or none)."""
        t = a["type"]
        if isinstance(t, dict) and "enum" in t:
            enum = t["enum"]
            return a["name"], "Status" if enum.split(".")[-1] == "status" else "Name", self.domain.enums[enum]
        if isinstance(t, str) and t.startswith("set<") and t[4:-1] in self.domain.enums:
            return a["name"], "Names", self.domain.enums[t[4:-1]]
        if isinstance(t, str) and t.startswith("map<"):
            return self.domain.families.get(a["name"], a["name"] + ".*"), self.TYPES[t[4:-1].split(",")[1].strip()], []
        if t not in self.TYPES:
            raise ValueError(f"ds has no field type for {a['name']}: {t}")
        return a["name"], self.TYPES[t], []

    def field(self, a: dict) -> str:
        name, ftype, values = self.field_type(a)
        args = f"{self.q(name)}, FieldType::{ftype}, {self.q(a.get('meaning', ''))}"
        builder = {"syntax": "syntax", "derived": "derived"}.get(a.get("source"), "writtenField")
        if values and builder == "writtenField":  # closed is a written field's: one ds sets is not checked against its values
            built = f"closed({args}, {{{', '.join(self.q(v) for v in values)}}})"
        else:
            built = f"{builder}({args})"
        # a field whose value a rename carries, as an entity's identity is (DS-1189: the domain's `identity`)
        return f"holdingIdentity({built})" if a.get("identity") else built

    @staticmethod
    def flag(a: dict) -> bool:
        return a["type"] == "bool"

    def fields_of(self, entity: str) -> str:
        """Its fields: an artefact's are artefact()'s and then its own; never the one ds keeps as its name; in the
        mapping's order for its kind where it gives one, else as declared."""
        artefact = self.domain.carries(entity, self.ARTEFACT)
        kind = self.domain.kind(entity)
        lifecycle = {a["name"] for a in self.domain.traits[self.ARTEFACT]["attributes"]} if artefact else set()
        own = [a for a in self.domain.members(entity, "attributes")
               if not self.flag(a) and a["name"] != self.domain.written_name.get(kind) and a["name"] not in lifecycle]
        if kind in self.domain.fields_order:
            order = self.domain.fields_order[kind]
            if sorted(order) != sorted(a["name"] for a in own):
                raise ValueError(f"the mapping orders {kind}'s fields {order}, but it has {[a['name'] for a in own]}")
            own.sort(key=lambda a: order.index(a["name"]))
        listed = "{" + ", ".join(self.field(a) for a in own) + "}"
        return f"plus(artefact(), {listed})" if artefact else listed

    def kind_row(self, entity: str) -> str:
        e = self.domain.entities[entity]
        flags = [a["name"] for a in self.domain.members(entity, "attributes") if self.flag(a)]
        parents = ", ".join(f"Kind::{k}" for k in self.domain.holders(entity))
        top = ", true" if e.get("top") else ""
        return (f"  k.push_back({{Kind::{self.domain.kind(entity)}, {self.q(e.get('meaning', ''))}, {self.fields_of(entity)}, "
                f"{{{', '.join(self.q(f) for f in flags)}}}, {{{parents}}}{top}}});")

    def artefact(self, module: str) -> str:
        """Metamodel::artefact(), the lifecycle trait's fields, defined by the module whose kinds carry it, artefacts, and by no
        other: one definition however many modules ds links (DS-1026)."""
        if module != "artefacts":
            return ""
        fields = ", ".join(self.field(a) for a in self.domain.traits[self.ARTEFACT]["attributes"] if not self.flag(a))
        return f"""// The fields every artefact carries: the domain's {self.ARTEFACT}.
std::vector<FieldSpec> Metamodel::artefact() {{ return {{{fields}}}; }}

"""

    def source(self, module: str) -> str:
        """The definitions, in namespace drift::ds::model: a module's kinds as Metamodel::append<Module> (DS-1026)."""
        rows = "\n".join(self.kind_row(e) for e in self.domain.module_entities(module))
        return f"""#include "drift/ds/model/Metamodel.hpp"

namespace drift {{
namespace ds {{
namespace model {{

{self.artefact(module)}// The kinds of the domain's module {module}, in the order of their identities.
void Metamodel::append{Names.pascal(module)}(std::vector<KindSpec>& k) {{
{rows}
}}

}}  // namespace model
}}  // namespace ds
}}  // namespace drift
"""

    def kinds_source(self) -> str:
        """Every kind of the domain ds has, as Metamodel::appendKinds, in the order of the mapping's table, and
        artefact(): ds's whole table of kinds, one file (DS-1189)."""
        named = {self.domain.kind(e["name"]): e["name"] for e in self.domain.domain["entities"] if self.domain.kind(e["name"])}
        missing = [k for k in self.domain.table if k not in named]
        unlisted = [k for k in named if k not in self.domain.table]
        if missing or unlisted or not self.domain.table:
            raise ValueError(f"the mapping's table and the domain's kinds differ: not in the domain {missing}, "
                             f"not in the table {unlisted}")
        rows = "\n".join(self.kind_row(named[k]) for k in self.domain.table)
        return f"""#include "drift/ds/model/Metamodel.hpp"

namespace drift {{
namespace ds {{
namespace model {{

{self.artefact("artefacts")}// Every kind of the domain, in the order of ds's table (the mapping's table).
void Metamodel::appendKinds(std::vector<KindSpec>& k) {{
{rows}
}}

}}  // namespace model
}}  // namespace ds
}}  // namespace drift
"""
