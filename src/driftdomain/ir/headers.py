"""The typed C++ of a domain: one header per enum and per entity."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.kind import Kind
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names


class Headers:
    """An enum class per enum; a struct per entity whose public members are its attributes only. Its refs live in
    the store's relation tables, never in the struct. A base entity is a C++ base."""

    def __init__(self, model: Model):
        self.model: Model = model

    def files(self) -> dict[str, str]:
        """Every header, by its path under the include root."""
        out = {}
        for e in self.model.enums.values():
            out[self.enum_path(e)] = self.enum_header(e)
        for k in self.model.order:
            out[self.path(k.domain, k.name)] = self.entity_header(k)
        return out

    @staticmethod
    def path(domain: str, name: str) -> str:
        """Where the header of a domain's enum or entity goes, under the include root."""
        return f"{Names.ident(domain)}/{Names.pascal(name)}.hpp"

    @staticmethod
    def enum_path(e: Enumeration) -> str:
        """Where an enum's header goes: by its C++ name, apart from a kind of the same name."""
        return f"{Names.ident(e.domain)}/{e.type_name}.hpp"

    @staticmethod
    def enum_header(e: Enumeration) -> str:
        """The header of an enum: its values, and text(), which writes one as the .dd does."""
        values = ",\n  ".join(Names.ident(v) for v in e.values)
        texts = "\n".join(f"    case {e.type_name}::{Names.ident(v)}: return {json.dumps(v, ensure_ascii=False)};" for v in e.values)
        ns = Names.ident(e.domain)
        return (f"// enum {e.domain}:{e.name}\n#pragma once\n\n#include <string_view>\n\n"
                f"namespace {ns} {{\n\nenum class {e.type_name} {{\n  {values}\n}};\n\n"
                f"/// The value as the domain writes it.\nconstexpr std::string_view text({e.type_name} value) {{\n"
                f"  switch (value) {{\n{texts}\n  }}\n  return {{}};\n}}\n\n}}  // namespace {ns}\n")

    def entity_header(self, k: Kind) -> str:
        """The header of an entity: its struct, its attributes as members with their defaults."""
        includes = {"<cstdint>", "<optional>", "<string>", "<vector>"}
        lines = []
        parent = self.model.kinds[k.parent] if k.parent else None
        if parent:
            includes.add(f'"{self.path(parent.domain, parent.name)}"')
        elif self.model.named(k):
            lines.append("  std::string name;")
        for a in k.own_attributes:
            includes |= self.includes(a)
            init = f" = {CppTypes.initializer(a, a.default)}" if a.has_default else ""
            lines.append(f"  {CppTypes.member(a)} {Names.ident(a.name)}{init};")
        # a ref is no member: it lives only in the store's relation table, indexed both ways (one source of truth)
        lines.append(f"\n  bool operator==(const {Names.pascal(k.name)}&) const = default;")
        base = f" : {parent.cpp}" if parent else ""
        inc = "\n".join(f"#include {i}" for i in sorted(includes, key=lambda s: (s.startswith('"'), s)))
        ns = Names.ident(k.domain)
        return (f"// entity {k.qname}\n#pragma once\n\n{inc}\n\n"
                f"namespace {ns} {{\n\nstruct {Names.pascal(k.name)}{base} {{\n" + "\n".join(lines) +
                f"\n}};\n\n}}  // namespace {ns}\n")

    def includes(self, a: Attribute) -> set[str]:
        """What a member of the attribute's type needs included."""
        t = CppTypes.member(a)
        out = set()
        if "std::set" in t:
            out.add("<set>")
        if "EnumSet" in t:
            out.add('"drift/dd/store/ByText.hpp"')
        if "std::map" in t:
            out.add("<map>")
        if a.enum:
            out.add(f'"{self.enum_path(a.enum)}"')
        out |= {f'"{self.enum_path(e)}"' for e in a.inner_enums.values()}
        return out
