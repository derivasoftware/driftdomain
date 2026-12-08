"""MetamodelTables: a module's kinds as the definitions of ds's Metamodel builders (DS-968)."""
from __future__ import annotations

import json

from driftdomain.ir.dsdomain import DsDomain


class MetamodelTables:
    """The fields every artefact carries (Metamodel::artefact()) and a module's kinds appended to the metamodel's
    (Metamodel::appendArtefacts(k)), in ds's own shapes: its field builders (writtenField, syntax, derived, closed)
    and KindSpec rows, parents as literal lists. A bool attribute is a flag of its kind, a map<text, T> the family
    `<name>.*`, the enum `status` FieldType::Status, any other enum a Name closed over its values."""

    TYPES = {"text": "Text", "name": "Name", "names": "Names", "params": "Params", "type": "Type", "int": "Number"}
    ARTEFACT = "common.artefact"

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
        if isinstance(t, str) and t.startswith("map<"):
            return a["name"] + ".*", self.TYPES[t[4:-1].split(",")[1].strip()], []
        if t not in self.TYPES:
            raise ValueError(f"ds has no field type for {a['name']}: {t}")
        return a["name"], self.TYPES[t], []

    def field(self, a: dict) -> str:
        name, ftype, values = self.field_type(a)
        args = f"{self.q(name)}, FieldType::{ftype}, {self.q(a.get('meaning', ''))}"
        if values:
            return f"closed({args}, {{{', '.join(self.q(v) for v in values)}}})"
        builder = {"syntax": "syntax", "derived": "derived"}.get(a.get("source"), "writtenField")
        return f"{builder}({args})"

    @staticmethod
    def flag(a: dict) -> bool:
        return a["type"] == "bool"

    def fields_of(self, entity: str) -> str:
        """Its fields: an artefact's are artefact()'s and then its own."""
        artefact = self.domain.descends(entity, self.ARTEFACT)
        own = self.domain.members(entity, "attributes", own=artefact)
        listed = "{" + ", ".join(self.field(a) for a in own if not self.flag(a)) + "}"
        return f"plus(artefact(), {listed})" if artefact else listed

    def kind_row(self, entity: str) -> str:
        e = self.domain.entities[entity]
        flags = [a["name"] for a in self.domain.members(entity, "attributes") if self.flag(a)]
        parents = ", ".join(f"Kind::{k}" for k in self.domain.holders(entity))
        return (f"  k.push_back({{Kind::{self.domain.kind(entity)}, {self.q(e.get('meaning', ''))}, {self.fields_of(entity)}, "
                f"{{{', '.join(self.q(f) for f in flags)}}}, {{{parents}}}}});")

    def source(self, module: str) -> str:
        """The definitions, in namespace drift::ds::model."""
        artefact = ", ".join(self.field(a) for a in self.domain.members(self.ARTEFACT, "attributes") if not self.flag(a))
        rows = "\n".join(self.kind_row(e) for e in self.domain.module_entities(module))
        return f"""#include "drift/ds/model/Metamodel.hpp"

namespace drift {{
namespace ds {{
namespace model {{

// The fields every artefact carries: the domain's {self.ARTEFACT}.
std::vector<FieldSpec> Metamodel::artefact() {{ return {{{artefact}}}; }}

// The kinds of the domain's module {module}, in the order of their identities.
void Metamodel::appendArtefacts(std::vector<KindSpec>& k) {{
{rows}
}}

}}  // namespace model
}}  // namespace ds
}}  // namespace drift
"""
