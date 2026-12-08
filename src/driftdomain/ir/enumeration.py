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
    clash: bool = False  # a kind of its domain has its C++ name: the enum takes the suffix Value

    @property
    def type_name(self) -> str:
        """Its C++ name in its domain's namespace."""
        return Names.pascal(self.name) + ("Value" if self.clash else "")

    @property
    def cpp(self) -> str:
        """Its qualified C++ name."""
        return f"::{Names.ident(self.domain)}::{self.type_name}"
