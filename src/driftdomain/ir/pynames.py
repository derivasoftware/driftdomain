"""How a dd name is written in the generated Python (DS-1170)."""
from __future__ import annotations

import keyword
import re
from collections import Counter

from driftdomain.ir.kind import Kind
from driftdomain.ir.names import Names


class PyNames:
    """The Python spelling of a domain's kinds and of their attributes and refs."""

    # what a generated class already has: the root's fields, its class variables, and what pydantic's BaseModel names
    TAKEN = frozenset({
        "id", "name", "dd_kind", "dd_abstract", "construct", "copy", "dict", "json", "parse_obj", "parse_raw",
        "parse_file", "from_orm", "schema", "schema_json", "validate", "update_forward_refs", "fields",
    })

    @staticmethod
    def classes(kinds: list[Kind]) -> dict[str, str]:
        """Each kind's class name, by its qualified name: its last word in Pascal case (structure.members.method ->
        Method), or every word of its name when another kind ends with the same word (Structure, StructureClass)."""
        last = {k.qname: Names.pascal(k.name.split(".")[-1]) for k in kinds}
        count = Counter(last.values())  # counted once: a count per name made it quadratic in the kinds (DS-1278)
        return {k.qname: Names.pascal(k.name) if count[last[k.qname]] > 1 else last[k.qname] for k in kinds}

    @staticmethod
    def field(name: str) -> str:
        """A Python identifier for a dd name: dashes and dots become underscores; a keyword, a name the generated class
        already has or one pydantic keeps for itself gains a trailing underscore."""
        out = re.sub(r"[^A-Za-z0-9_]", "_", name)
        if out[0].isdigit():
            out = "_" + out
        taken = keyword.iskeyword(out) or out in PyNames.TAKEN or out.startswith(("model_", "dd_"))
        return out + "_" if taken else out
