"""An attribute an entity or a trait declares."""
from __future__ import annotations

from dataclasses import dataclass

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

    @property
    def type_text(self) -> str:
        """The type as a message names it."""
        return self.enum.name if self.enum else str(self.type)
