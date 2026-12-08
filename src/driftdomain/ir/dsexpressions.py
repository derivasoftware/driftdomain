"""DsExpressions: a check's expressions as C++ over ds's model (DS-968)."""
from __future__ import annotations

import json

from driftdomain.ir.dsdomain import DsDomain


class DsExpressions:
    """A check's expressions over ds's model, one binding at a time: a field is read once before the check (absent
    and with no default, the binding is skipped: IR.md decision 5), a ref or an inverse is a set of ids collected
    once per check from the index (`ofKind`), and anything else is refused, naming the form. `reads` and `sets`
    gather what the expressions need, for DsChecks to write ahead of them."""

    def __init__(self, domain: DsDomain, env: dict):
        self.domain: DsDomain = domain
        self.env: dict = env  # variable -> entity
        self.reads: dict = {}  # C++ name -> (variable, field, default text or None)
        self.sets: dict = {}  # C++ name -> (relation kind, the end it collects: from or to)

    @staticmethod
    def q(text: str) -> str:
        return json.dumps(text, ensure_ascii=False)

    def expr(self, e: dict) -> str:
        """The C++ bool or text of `e`."""
        if "lit" in e:
            return self.literal(e["lit"])
        if "enum" in e:
            return f"std::string({self.q(e['enum'])})"
        if "path" in e:
            return self.path(e["path"])
        if "call" in e:
            return self.call(e)
        return self.operation(e)

    def literal(self, value: object) -> str:
        if isinstance(value, bool):
            return "true" if value else "false"
        return f"std::string({self.q(str(value))})"

    def operation(self, e: dict) -> str:
        op = e.get("op")
        if op == "not":
            return f"!({self.expr(e['e'])})"
        if op in ("and", "or"):
            return f"({self.expr(e['l'])} {'&&' if op == 'and' else '||'} {self.expr(e['r'])})"
        if op in ("==", "!="):
            return f"({self.expr(e['l'])} {op} {self.expr(e['r'])})"
        raise ValueError(f"ds checks have no form {json.dumps(e)[:80]}")

    def path(self, path: list) -> str:
        """A variable's id, one of its fields, or a bare word: an enum value written where a value goes."""
        if path[0] not in self.env:
            if len(path) == 1:
                return f"std::string({self.q(path[0])})"
            raise ValueError(f"ds checks have no path {'.'.join(path)}")
        if len(path) == 1:
            return f"{path[0]}.id"
        if len(path) > 2:
            raise ValueError(f"ds checks have no path {'.'.join(path)}")
        return self.field(path[0], path[1])

    def field(self, var: str, step: str) -> str:
        if step in ("id", "name"):
            return f"{var}.{step}"
        a = self.domain.member(self.env[var], "attributes", step)
        if a is None:
            raise ValueError(f"{self.env[var]} has no attribute {step}")
        default = a.get("default")
        text = None if "default" not in a else ("" if isinstance(default, (list, dict)) else str(default).lower()
                                                   if isinstance(default, bool) else str(default))
        name = f"{var}_{step.replace('-', '_')}"
        self.reads[name] = (var, step, text)
        return name

    def related(self, var: str, step: str) -> str | None:
        """The set of ids `var` reaches by the ref `step`, or that reach it when `step` is an inverse; None when it
        is neither."""
        entity = self.env[var]
        if self.domain.member(entity, "refs", step):
            name, kind, end = f"{step.replace('-', '_')}_from", step, "from"
        else:
            ref = self.domain.inverse(entity, step)
            if ref is None:
                return None
            name, kind, end = f"{ref['name'].replace('-', '_')}_to", ref["name"], "to"
        self.sets[name] = (kind, end)
        return name

    def call(self, e: dict) -> str:
        fn, args = e["call"], e["args"]
        if fn not in ("empty", "written") or len(args) != 1 or len(args[0].get("path", [])) != 2:
            raise ValueError(f"ds checks have no call {fn}({json.dumps(args)[:60]})")
        var, step = args[0]["path"]
        related = self.related(var, step)
        if related is not None:
            return f"({related}.count({var}.id) {'==' if fn == 'empty' else '!='} 0)"
        if fn == "written":
            return f"({var}.fields.count({self.q(step)}) > 0)"
        return f"{self.field(var, step)}.empty()"

    def message(self, template: str) -> str:
        """The message: its text, and each {key} as a path reads it."""
        parts, i = [], 0
        while (j := template.find("{", i)) >= 0:
            k = template.find("}", j)
            parts += [self.q(template[i:j]), self.path(template[j + 1:k].split("."))]
            i = k + 1
        parts.append(self.q(template[i:]))
        return " + ".join(p for p in parts if p != '""') or '""'
