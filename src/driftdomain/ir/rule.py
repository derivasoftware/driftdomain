"""A rule as an instance runs it."""
from __future__ import annotations

from dataclasses import dataclass


@dataclass
class Rule:
    """A rule: its code, its severity, its expression, its message, its name and the domain whose names it writes."""

    code: str
    severity: str
    expr: dict
    message: str | None
    label: str  # for "{name} breaks {rule}"
    domain: str
