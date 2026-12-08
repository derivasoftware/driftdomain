"""An any over a kind, walked through an index when its where ties a member's value to something outside it."""
from __future__ import annotations

import json

from driftdomain.ir.expressions import Expressions
from driftdomain.ir.joins import Joins
from driftdomain.ir.names import Names


class KeyedAny:
    """`any(k o where ... and same(o.f, P) ...)` or `... o.f == P ...`, P not reading o: a member whose o.f does not
    match P fails that conjunct, and so the whole where (an `and` is eager), so only the members of P's bucket are
    walked, from an index of o.f built once per store. A P that reads an absent value has no bucket: every member's
    where would read it too and fail (Evaluator::passes). Order inside a bucket is the instances' order."""

    ELEMENTS = {"text": "std::string", "int": "std::int64_t", "float": "double", "bool": "bool"}

    def __init__(self, expressions: Expressions):
        self.x: Expressions = expressions

    def head(self, e: dict, env: dict, domain: str, var: str, kind: str, ok: str) -> str | None:
        """The loop's head over P's bucket, or None when the where ties no member's value to anything outside."""
        for term in Joins.conjuncts(e.get("where")):
            tie = self.tie(term, e["var"])
            if not tie:
                continue
            step, probe, same = tie
            key, kt = self.x.expr({"path": ["m", step]}, {"m": ("m", kind)}, domain)
            pc, pt = self.x.expr(probe, env, domain)
            ktype = self.key_type(kt, pt, same)
            if not ktype:
                continue
            norm = "drift::dd::store::Values::unique" if same else ""
            index = self.index(kind, step, same, ktype, f"{norm}({key})", ok.replace(var, "m"))
            return (f"const std::vector<int>& b_{var} = [&]() -> const std::vector<int>& {{ "
                    f"static const std::vector<int> kNone; {ktype} k; "
                    f"try {{ k = {norm}({pc}); }} catch (const drift::dd::store::Skip&) {{ return kNone; }} "
                    f"const auto& idx = {index}(); const auto it = idx.find(k); return it == idx.end() ? kNone : it->second; }}(); "
                    f"for (int {var} : b_{var})")
        return None

    @staticmethod
    def tie(term: dict, var: str) -> tuple[str, dict, bool] | None:
        """(o's member, P, whether by same) when the term is same(o.f, P) or o.f == P (either side), P not reading o."""
        if term.get("call") == "same" and len(term.get("args", [])) == 2:
            sides, same = term["args"], True
        elif term.get("op") == "==":
            sides, same = [term["l"], term["r"]], False
        else:
            return None
        for mine, other in (sides, sides[::-1]):
            path = mine.get("path", []) if isinstance(mine, dict) else []
            if len(path) == 2 and path[0] == var and var not in Joins.vars_of(other, {var}):
                return path[1], other, same
        return None

    def key_type(self, kt: tuple, pt: tuple, same: bool) -> str | None:
        """The index's key type: a sorted list of a ref's ids or a list's values (same), or a value (==); None when
        the two sides are not of one such type."""
        if same and kt[0] == pt[0] == "set":
            return "std::vector<int>"
        if same and kt[0] == pt[0] == "list" and kt[1] == pt[1]:
            element = self.ELEMENTS.get(self.x.PRIMITIVE_TYPES.get(self.x.quantifiers.element_name(kt[1]), ""))
            return f"std::vector<{element}>" if element else None
        if not same and kt == pt and kt[0] in ("text", "int"):
            return self.ELEMENTS[kt[0]]
        return None

    def index(self, kind: str, step: str, same: bool, ktype: str, key: str, ok: str) -> str:
        """The member giving the index of o.f over the kind's instances, built at its first call; one per kind,
        member and form, shared by every any that walks it."""
        name = f"any_index_{Names.ident(kind)}_{Names.ident(step)}_{'same' if same else 'eq'}"
        table = f"std::map<{ktype}, std::vector<int>>"
        self.x.members.add(f"{name}_", "", f"std::optional<{table}> {name}_;  // built at the first {name}()")
        body = (f"const {table}& Store::{name}() {{\n  if (!{name}_) {{\n    {table} idx;\n"
                f"    for (int m = 0; m < static_cast<int>(instances.size()); ++m) {{\n      if (!({ok})) continue;\n"
                f"      try {{\n        idx[{key}].push_back(m);\n      }} catch (const drift::dd::store::Skip&) {{\n"
                f"      }}  // no value: in no bucket\n    }}\n    {name}_ = std::move(idx);\n  }}\n  return *{name}_;\n}}")
        self.x.members.add(name, body, f"const {table}& {name}();")
        return name
