"""How a domain's kinds are named in the languages with classes (DS-1170)."""
from __future__ import annotations

from collections import Counter

from driftdomain.ir.kind import Kind
from driftdomain.ir.names import Names


class PyNames:
    """The class names of a domain's kinds."""

    @staticmethod
    def classes(kinds: list[Kind]) -> dict[str, str]:
        """Each kind's class name, by its qualified name: its last word in Pascal case (structure.members.method ->
        Method), or every word of its name when another kind ends with the same word (Structure, StructureClass)."""
        last = {k.qname: Names.pascal(k.name.split(".")[-1]) for k in kinds}
        count = Counter(last.values())  # counted once: a count per name made it quadratic in the kinds (DS-1278)
        return {k.qname: Names.pascal(k.name) if count[last[k.qname]] > 1 else last[k.qname] for k in kinds}
