"""The calls an expression makes, as C++ over the generated store."""
from __future__ import annotations

import json

from driftdomain.ir.expressions import Expressions
from driftdomain.ir.quantifiers import Quantifiers


class Calls:
    """One member per call the IR names, found by its name; each gives (C++ code, type) as Expressions does."""

    def __init__(self, expressions: Expressions):
        self.x: Expressions = expressions
        self.table = {
            "empty": self.empty, "count": self.count, "matches": self.matches, "changed": self.changed,
            "written": self.written, "intersects": self.intersects, "base": self.base, "revision": self.revision,
            "changed-keys": self.changed_keys, "no-cycle": self.no_cycle, "stem": self.stem,
            "one-edit-apart": self.one_edit_apart, "join": self.join,
        }

    def call(self, e: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """The call's C++ and its type; a call the generator does not translate is refused."""
        fn = e["call"]
        if fn not in self.table:
            raise ValueError(f"no function {fn}")
        return self.table[fn](e["args"], env, domain)

    def _arg(self, args: list, i: int, env: dict, domain: str) -> str:
        return self.x.expr(args[i], env, domain)[0]

    def empty(self, args: list, env: dict, domain: str):
        return f"{self._arg(args, 0, env, domain)}.empty()", ("bool",)

    def count(self, args: list, env: dict, domain: str):
        return f"static_cast<int>({self._arg(args, 0, env, domain)}.size())", ("int",)

    def matches(self, args: list, env: dict, domain: str):
        c, rx = self._arg(args, 0, env, domain), self._arg(args, 1, env, domain)
        return f"std::regex_search({c}, std::regex({rx}))", ("bool",)

    def changed(self, args: list, env: dict, domain: str):
        idc, _, rest = self.x.walk(args[0]["path"], env)
        return f"changed({idc}, {json.dumps(rest[-1])})", ("bool",)

    def written(self, args: list, env: dict, domain: str):
        idc, _, rest = self.x.walk(args[0]["path"], env)
        if not rest:
            raise ValueError("written takes a path to an attribute or a ref")
        return f"at({idc}).keys.count({json.dumps(rest[-1])}) > 0", ("bool",)

    def intersects(self, args: list, env: dict, domain: str):
        a, b = self._arg(args, 0, env, domain), self._arg(args, 1, env, domain)
        return f"drift::dd::store::Values::intersects({a}, {b})", ("bool",)

    def _name_text(self, fn: str, args: list, env: dict, domain: str) -> str:
        c, t = self.x.expr(args[0], env, domain)
        if t[0] not in ("entity", "text"):
            raise ValueError(f"{fn} takes a text or an entity")
        return f"at({c}).name" if t[0] == "entity" else c

    def base(self, args: list, env: dict, domain: str):
        return f"drift::dd::store::Values::baseOf({self._name_text('base', args, env, domain)})", ("text",)

    def revision(self, args: list, env: dict, domain: str):
        return f"drift::dd::store::Values::revisionOf({self._name_text('revision', args, env, domain)})", ("int",)

    def stem(self, args: list, env: dict, domain: str):
        return f"drift::dd::store::Values::stem({self._name_text('stem', args, env, domain)})", ("text",)

    def one_edit_apart(self, args: list, env: dict, domain: str):
        a = self._name_text("one-edit-apart", args[:1], env, domain)
        b = self._name_text("one-edit-apart", args[1:2], env, domain)
        return f"drift::dd::store::Values::oneEditApart({a}, {b})", ("bool",)

    def join(self, args: list, env: dict, domain: str):
        """join(collection, separator): a list of texts' members, or a ref's instances' names, the separator between
        each two (the engine's Calls::join)."""
        c, t = self.x.expr(args[0], env, domain)
        sep = self._arg(args, 1, env, domain)
        if t[0] == "set":
            return (f"[&]() {{ std::string o; bool first = true; for (int t_ : {c}) {{ o += (first ? std::string() : "
                    f"std::string({sep})) + at(t_).name; first = false; }} return o; }}()"), ("text",)
        if t[0] == "list" and Quantifiers.element_name(t[1]) == "text":
            return f"drift::dd::store::Values::join({c}, {sep})", ("text",)
        raise ValueError(f"join takes a ref's instances or a list of texts, not a {t[1] if t[0] == 'list' else t[0]}")

    def changed_keys(self, args: list, env: dict, domain: str):
        a, b = self._arg(args, 0, env, domain), self._arg(args, 1, env, domain)
        ex = self._arg(args, 2, env, domain) if len(args) > 2 else "std::vector<std::string>{}"
        return f"drift::dd::store::Values::changedKeys({a}, {b}, {ex})", ("list", "list<text>")

    def no_cycle(self, args: list, env: dict, domain: str):
        idc, kind, rest = self.x.walk(args[0]["path"], env)
        r = self.x.model.ref(kind, rest[-1])
        name = f"no_cycle_{r.table}"
        body = (f"bool Store::{name}(int start) const {{\n  std::vector<int> todo = {r.table}.targets(start);\n"
                f"  std::set<int> seen;\n  while (!todo.empty()) {{\n    const int x = todo.back();\n    todo.pop_back();\n"
                f"    if (x == start) return false;\n    if (!seen.insert(x).second) continue;\n"
                f"    for (int y : {r.table}.targets(x)) todo.push_back(y);\n  }}\n  return true;\n}}")
        self.x.members.add(name, body, f"bool {name}(int start) const;")
        return f"{name}({idc})", ("bool",)
