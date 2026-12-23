"""An enum of a domain or of a trait."""
from __future__ import annotations

from dataclasses import dataclass

from driftdomain.ir.names import Names


@dataclass
class Enumeration:
    """An enum as the generated code declares it: an enum class in its domain's namespace."""

    domain: str
    name: str
    values: list[str]
    trait: str = ""  # the trait that declares it: one enum, though each domain that uses the trait has it in its namespace

    @property
    def type_name(self) -> str:
        """Its name in every face."""
        return Names.type(self.name)

    @property
    def cpp(self) -> str:
        """Its qualified C++ name."""
        return f"::{Names.ident(self.domain)}::{self.type_name}"
