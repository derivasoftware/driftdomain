"""A ref an entity declares, or a layer adds."""
from __future__ import annotations

from dataclasses import dataclass

from driftdomain.ir.names import Names


@dataclass
class Ref:
    """A ref: its target kinds (joined by |), its multiplicity, its base, its inverse and its relation table."""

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
        """The store member that holds its pairs."""
        return "rel_" + Names.ident(self.owner.replace(":", "_")) + "_" + Names.ident(self.name)
