"""How a generated store reads an instance written more than once (DS-955)."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.model import Model


class Reopening:
    """Each kind's MergeSpec, as the engine's InstanceLoader makes it from its model: a text attribute joins, a list or
    a set gathers its members, anything else (an enum, a number, a bool, a date, a map) is kept as first written."""

    def __init__(self, model: Model):
        self.model = model

    @staticmethod
    def joins(a: Attribute) -> bool:
        return not a.enum and str(a.type).strip() == "text"

    @staticmethod
    def gathers(a: Attribute) -> bool:
        return not a.enum and str(a.type).strip().startswith(("list<", "set<"))

    def specs(self) -> str:
        """The rows of load's kMerge: each kind with an attribute that joins or gathers."""
        rows = []
        for k in self.model.order:
            attributes = self.model.attributes(k)
            joined = ", ".join(json.dumps(a.name) for a in attributes if self.joins(a))
            listed = ", ".join(json.dumps(a.name) for a in attributes if self.gathers(a))
            if joined or listed:
                rows.append(f"    {{{json.dumps(k.qname)}, {{{{{joined}}}, {{{listed}}}}}}},")
        return "\n".join(rows)

    def code(self) -> tuple[str, str]:
        """What load reads the document through, and what it says after: the merged document, and W-ATTR-REOPENED for
        each value written twice differently that cannot add up, on an instance of a loaded kind."""
        before = f"""  // an instance written more than once is read as one, as the engine's InstanceLoader reads it (DS-955)
  static const drift::dd::store::Reopenings::Specs kMerge{{
{self.specs()}
  }};
  drift::dd::store::Reopenings::Conflicts reopened;
  const auto merged = drift::dd::store::Reopenings::merged(doc, kMerge, reopened);
"""
        after = """  for (const auto& r : reopened)
    if (instances[r.first].kind >= 0) report("W-ATTR-REOPENED", "warning", static_cast<int>(r.first), r.second);
"""
        return before, after
