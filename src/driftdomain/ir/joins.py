"""How a check's next variable is reached from the ones already bound, without walking every instance."""
from __future__ import annotations

from driftdomain.ir.expressions import Expressions


class Joins:
    """The index a variable ranges over when an equality ties it to a bound variable: a ref's forward or backward
    index, or a key computed once per instance."""

    def __init__(self, expressions: Expressions):
        self.x: Expressions = expressions
        self.pending: dict[str, str] = {}  # the check's variables and their kinds, bound or not yet

    @staticmethod
    def conjuncts(e: dict | None) -> list[dict]:
        """The terms of an `and`, flattened; the expression alone when it is no `and`."""
        if not e:
            return []
        if e.get("op") == "and":
            return Joins.conjuncts(e["l"]) + Joins.conjuncts(e["r"])
        return [e]

    @staticmethod
    def _equal_paths(e: dict) -> bool:
        return e.get("op") == "==" and "path" in e.get("l", {}) and "path" in e.get("r", {})

    def walk_by_index(self, var: str, where: dict | None, env: dict) -> str | None:
        """C++ for the ids `var` ranges over when a conjunct of `where` ties it to a variable already bound through a
        ref: `x.ref == var` gives the ref's targets of x (its forward index), `var.ref == x` the ref's sources of x (its
        backward index). None when no conjunct does: then var ranges over every instance."""
        for e in filter(self._equal_paths, self.conjuncts(where)):
            for a, b in ((e["l"]["path"], e["r"]["path"]), (e["r"]["path"], e["l"]["path"])):
                found = self._tie(var, a, b, env)
                if found is not False:
                    return found
        return None

    def _tie(self, var: str, a: list[str], b: list[str], env: dict):
        """The index of one equality, side `a` against side `b`; False when it ties nothing here."""
        if not (a[0] in env and a[0] != ""):
            return False
        found = self._tie_forward(var, a, b, env)
        if found:
            return found
        return self._tie_backward(var, a, b, env)

    def _tie_forward(self, var: str, a: list[str], b: list[str], env: dict) -> str | None:
        """`x.step == var`: the step's forward index from x, or None."""
        if len(a) == 2 and b == [var]:
            idc, kind = env[a[0]]
            return self._forward(kind, a[1], idc)
        return None

    def _tie_backward(self, var: str, a: list[str], b: list[str], env: dict):
        """`x == var.step`: the step's backward index to x (None when the step is empty); False when not this form."""
        if len(a) == 1 and len(b) == 2 and b[0] == var:
            return None if not b[1] else self._sources_of(var, b[1], env[a[0]][0])
        return False

    def _forward(self, kind: str, step: str, idc: str) -> str | None:
        r = self.x.model.ref(kind, step)
        if r:
            return f"{r.table}.targets({idc})"
        invs = self.x.model.inverses(kind, step)
        return self.x.across(invs, "sources", idc) if invs else None

    def _sources_of(self, var: str, step: str, idc: str) -> str | None:
        kind = self.pending.get(var)
        r = self.x.model.ref(kind, step) if kind else None
        if r:
            return f"{r.table}.sources({idc})"
        invs = self.x.model.inverses(kind, step) if kind else []
        return self.x.across(invs, "targets", idc) if invs else None

    @staticmethod
    def vars_of(e: object, names: set[str]) -> set[str]:
        """The check variables an expression reads."""
        if isinstance(e, dict) and "path" in e:
            return {e["path"][0]} & names
        items = e.values() if isinstance(e, dict) else e if isinstance(e, list) else []
        out: set[str] = set()
        for v in items:
            out |= Joins.vars_of(v, names)
        return out

    def shared_join(self, var: str, c: dict, bound: list[str], names: set[str]):
        """(var's collection, the bound variables' collection) when `intersects` of the two is a conjunct of `where`:
        a member of var's kind that shares nothing with the other fails it, so the whole where. None otherwise."""
        for e in self.conjuncts(c.get("where")):
            if e.get("call") != "intersects" or len(e.get("args", [])) != 2:
                continue
            l, r = e["args"]
            for mine, other in ((l, r), (r, l)):
                theirs = self.vars_of(other, names)
                if self.vars_of(mine, names) == {var} and theirs and theirs <= set(bound):
                    return mine, other
        return None

    def hash_join(self, var: str, c: dict, bound: list[str], names: set[str]):
        """(key expression of var, key expression of the bound variables) when an equality ties them: in `where`, or
        in a `never` assertion (a binding where it fails gives no finding either way). None otherwise."""
        exprs = self.conjuncts(c.get("where"))
        if c.get("assert", {}).get("mode") == "never":  # none: each binding that passes where is a finding
            exprs += self.conjuncts(c["assert"]["expr"])
        for e in (x for x in exprs if x.get("op") == "=="):
            for mine, other in ((e["l"], e["r"]), (e["r"], e["l"])):
                theirs = self.vars_of(other, names)
                if self.vars_of(mine, names) == {var} and theirs and theirs <= set(bound):
                    return mine, other
        return None
