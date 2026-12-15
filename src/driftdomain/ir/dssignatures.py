"""DsSignatures: a signature's types as ds's InterfaceContracts compares them, in a check's expressions (DS-958)."""
from __future__ import annotations

import json

from driftdomain.ir.dsexpressions import DsExpressions


class DsSignatures:
    """unqualified and join, for the DsExpressions that calls them (DS-958, DS-1131): a written type as the idea it
    commits to, and a parameter list's types so, joined, each call noting the helpers it needs in the expressions' uses."""

    def __init__(self, x: DsExpressions):
        self.x: DsExpressions = x

    def unqualified(self, args: list) -> str:
        """unqualified(t): a written type as the idea it commits to, ds's WrittenType::unqualified without the spaces,
        as InterfaceContracts compares two signatures (DS-958); of a text only, a list is join's."""
        if len(args) != 1 or args[0].get("call") == "each":
            raise ValueError(f"ds checks have no unqualified of {json.dumps(args)[:60]} but of a text, or joined")
        self.x.uses.add("idea")
        return f"idea({self.x.expr(args[0])})"

    def join(self, args: list) -> str:
        """join(members(E), sep), an enum's values (DS-1109), or join(unqualified(each(x.params, "type")), sep), a
        parameter list's types (DS-958); any other list is refused, named."""
        if len(args) == 2 and args[0].get("call") == "members" and isinstance(args[1].get("lit"), str):
            return self.members(args)
        return self.types(args)

    def members(self, args: list) -> str:
        """join(members(E), sep): E's values joined by sep, one text written once, as ds's metamodel writes a closed
        field's values (DS-1109)."""
        path = args[0].get("args", [{}])[0].get("path", []) if len(args[0].get("args", [])) == 1 else []
        if len(path) != 1 or path[0] not in self.x.domain.enums:
            raise ValueError(f"ds checks have no members of {json.dumps(args[0])[:60]}")
        return self.x.q(args[1]["lit"].join(self.x.domain.enums[path[0]]))

    def types(self, args: list) -> str:
        """join(unqualified(each(x.params, "type")), sep): x's parameters' types, each as its idea, joined by sep in
        their order, as InterfaceContracts writes a signature's (DS-958); any other list is refused, named."""
        inner = args[0] if len(args) == 2 and isinstance(args[1].get("lit"), str) else {}
        each = inner.get("args", [{}])[0] if inner.get("call") == "unqualified" and len(inner.get("args", [])) == 1 else {}
        of = each.get("args", []) if each.get("call") == "each" else []
        path = of[0].get("path", []) if len(of) == 2 and of[1].get("lit") == "type" else []
        if len(path) != 2 or not self.x.params(path[0], path[1]):
            raise ValueError(f"ds checks have no join of {json.dumps(args)[:80]} but of a parameter list's unqualified types")
        self.x.uses |= {"idea", "types"}
        return f"types({path[0]}.params, {self.x.q(args[1]['lit'])})"
