"""DsNeeds: the ds steps a generated class of checks needs run first, from what its checks read (DS-1070)."""
from __future__ import annotations


class DsNeeds:
    """The steps of ds's Checker whose makings the checks read: each step the mapping says makes a relation they read
    or writes a field they read, by its key, in key order. A generated class says them in needs(), beside run()."""

    def __init__(self, steps: dict, fields: set):
        self.steps: dict = steps  # the mapping's steps: key -> {"relations": [...], "fields": [...]}
        self.fields: set = fields  # the fields the checks read, by name

    @staticmethod
    def relations(every: dict) -> set:
        """The relations of ds the sets are made of: a set's, a closure's and the sets its where reads, a member
        index's, a cycle walk's (DS-1070)."""
        out: set = set()
        for how, of in every.values():
            if how == "closure":
                out |= {of[1]} | {kind for kind, _ in dict(of[7]).values()}
            elif how in ("members", "cycles"):
                out.add(of[0] if how == "members" else of)
            else:
                out.add(how)
        return out

    def needs(self, every: dict) -> list[str]:
        """The ds steps that make what the checks read, by their keys in ds's Checker, in key order: each step the
        mapping says makes a relation they read or writes a field they read (DS-1070)."""
        relations = self.relations(every)
        return sorted(step for step, made in self.steps.items()
                      if self.meets(relations, made.get("relations", [])) or self.meets(self.fields, made.get("fields", [])))

    @staticmethod
    def meets(read: set, made: list) -> bool:
        """Whether a step's makings meet what is read: * on either side any of the other; a name ending .* each name
        it begins (escape.* is escape.<name>)."""
        if not read or not made:
            return False
        if "*" in made or "*" in read:
            return True
        return any(r == m or (m.endswith(".*") and r.startswith(m[:-1])) for r in read for m in made)
