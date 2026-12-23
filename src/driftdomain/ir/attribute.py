"""An attribute an entity or a trait declares."""
from __future__ import annotations

from dataclasses import dataclass, field

from driftdomain.ir.enumeration import Enumeration


@dataclass
class Attribute:
    """An attribute: its type (a type text, or an enum), whether it is optional, its default and its owner."""

    name: str
    type: object  # a type string, or {"enum": name}
    optional: bool
    default: object
    has_default: bool
    enum: Enumeration | None
    owner: str  # the qualified kind (or trait) that declares it
    held: bool = False  # held down the containment tree (DS-962)
    inner_enums: dict = field(default_factory=dict)  # the enums its type text names inside a collection, by name
    clause: str = ""  # syntax(<clause>): its text is that clause of the rule language (DS-960)

    @property
    def closed(self) -> Enumeration | None:
        """The enum its values come from: its own, or the element's of a list or a set of one (outside(), DS-1109)."""
        if self.enum:
            return self.enum
        t = str(self.type).strip()
        for outer in ("list<", "set<"):
            if t.startswith(outer) and t.endswith(">"):
                return self.inner_enums.get(t[len(outer):-1].strip())
        return None

    @property
    def element_enum(self) -> Enumeration | None:
        """The enum the members of its collection are values of: a list's, a set's or a map's values."""
        if self.enum:
            return None
        t = str(self.type).strip()
        return self.inner_enums.get(t[4:-1].split(",", 1)[-1].strip()) if t.startswith("map<") else self.closed

    @property
    def type_text(self) -> str:
        """The type as a message names it."""
        return self.enum.name if self.enum else str(self.type)
