"""An entity of a domain, with what it declares itself."""
from __future__ import annotations

from dataclasses import dataclass, field

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.names import Names
from driftdomain.ir.ref import Ref
from driftdomain.ir.rule import Rule


@dataclass
class Kind:
    """An entity: its parent, its name pattern and its own attributes, refs, rules, transitions and trait enums."""

    qname: str
    domain: str
    name: str
    parent: str | None  # qualified kind, or None for a base
    name_pattern: str | None
    revision: str | None = None  # where a name's revision starts, when its names carry one (DS-961)
    own_attributes: list[Attribute] = field(default_factory=list)  # its own and its traits', in its struct
    own_refs: list[Ref] = field(default_factory=list)
    own_rules: list[Rule] = field(default_factory=list)  # entity, trait, attribute and ref rules declared here
    transitions: list[tuple[str, set]] = field(default_factory=list)
    enums: list[Enumeration] = field(default_factory=list)  # the trait enums its struct needs
    abstract: bool = False  # no instance is of it, only of a kind derived from it (DS-974)

    @property
    def type_name(self) -> str:
        """Its name in every face."""
        return Names.type(self.name)

    @property
    def cpp(self) -> str:
        """Its struct's qualified C++ name."""
        return f"::{Names.ident(self.domain)}::{self.type_name}"

    @property
    def id(self) -> str:
        """Its identifier in the generated store's names."""
        return "K_" + Names.ident(self.qname.replace(":", "_"))
