"""DsExpressions: a check's expressions as C++ over ds's model, for one entity (DS-968)."""
from __future__ import annotations

import json

from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.names import Names


class DsExpressions:
    """A check's expressions over one entity of ds's model, written to cost no more than ds's own: a field is read
    once, by reference, through a key made once (a function-local static), and absent with no default it skips the
    binding (IR.md decision 5); a literal compares as a C string; a ref or an inverse is a set of the ids it
    reaches, views into the model's own relations in a hash set, made once per walk (`visitOfKind`, nothing copied). Anything
    else is refused, naming the form. `reads` (in the order first read), `keys` and `sets` gather what the
    expressions need, for DsChecks to write ahead of them."""

    def __init__(self, domain: DsDomain, env: dict):
        self.domain: DsDomain = domain
        self.env: dict = env  # variable -> entity
        self.reads: dict = {}  # C++ name -> (variable, key constant, default constant or None)
        self.keys: dict = {}  # C++ constant -> its text
        self.sets: dict = {}  # C++ name -> (relation kind, the end it collects: from or to)

    @staticmethod
    def q(text: str) -> str:
        return json.dumps(text, ensure_ascii=False)

    def key(self, text: str) -> str:
        """The constant holding `text`, made once."""
        name = "k" + Names.pascal(text if text else "empty")
        self.keys[name] = text
        return name

    def expr(self, e: dict) -> str:
        """The C++ bool, text or C string of `e`."""
        if "lit" in e:
            return self.literal(e["lit"])
        if "enum" in e:
            return self.q(e["enum"])
        if "path" in e:
            return self.path(e["path"])
        if "call" in e:
            return self.call(e)
        return self.operation(e)

    def literal(self, value: object) -> str:
        if isinstance(value, bool):
            return "true" if value else "false"
        return self.q(str(value))

    def operation(self, e: dict) -> str:
        op = e.get("op")
        if op == "not":
            return f"!({self.expr(e['e'])})"
        if op in ("and", "or"):
            return f"({self.expr(e['l'])} {'&&' if op == 'and' else '||'} {self.expr(e['r'])})"
        if op in ("==", "!="):
            left, right = self.expr(e["l"]), self.expr(e["r"])
            if left.startswith('"') and right.startswith('"'):
                raise ValueError(f"ds checks have no form comparing two literals ({left} {op} {right})")
            if left.startswith('"'):
                left, right = right, left  # the text on the left: std::string == const char*
            return f"({left} {op} {right})"
        if op == "in":
            return self.undeclared(e)
        raise ValueError(f"ds checks have no form {json.dumps(e)[:80]}")

    def undeclared(self, e: dict) -> str:
        """`"k" in unknown(x)`: x writes the field k and its kind does not declare it (DS-1028), as ds's metamodel says."""
        right = e["r"]
        if "lit" not in e["l"] or right.get("call") != "unknown" or len(right["args"]) != 1 or \
                len(right["args"][0].get("path", [])) != 1 or right["args"][0]["path"][0] not in self.env:
            raise ValueError(f"ds checks have no form {json.dumps(e)[:80]}")
        var, key = right["args"][0]["path"][0], self.key(str(e["l"]["lit"]))
        return f"({var}.fields.count({key}) != 0 && context.metamodel().fieldOf({var}.kind, {key}) == nullptr)"

    def path(self, path: list) -> str:
        """A variable's id, one of its fields, or a bare word: an enum value written where a value goes."""
        if path[0] not in self.env:
            if len(path) == 1:
                return self.q(path[0])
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
        default = None
        if "default" in a:
            d = a["default"]
            default = self.key("" if isinstance(d, (list, dict)) else str(d).lower() if isinstance(d, bool) else str(d))
        name = f"{var}_{step.replace('-', '_')}"
        self.reads.setdefault(name, (var, self.key(step), default))
        return name

    def related(self, var: str, step: str) -> str | None:
        """The set of ids `var`'s ref `step` leaves from, or that its inverse `step` reaches; None when neither."""
        entity = self.env[var]
        if self.domain.member(entity, "refs", step):
            kind, end = step, "from"
        else:
            ref = self.domain.inverse(entity, step)
            if ref is None:
                return None
            kind, end = ref["name"], "to"
        name = f"{kind.replace('-', '_')}_{end}"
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
            return f"({var}.fields.find({self.key(step)}) != {var}.fields.end())"
        return f"{self.field(var, step)}.empty()"

    @staticmethod
    def plain(text: str) -> str:
        """Text outside the keys as a message writes it: }} is one brace (the engine's Template::plain)."""
        return text.replace("}}", "}")

    def message(self, template: str) -> str:
        """The message: its text, and each {key} as a path reads it; {{ and }} write a brace (DS-1028)."""
        parts, i, text = [], 0, ""
        while (j := template.find("{", i)) >= 0:
            if template[j + 1:j + 2] == "{":
                text += self.plain(template[i:j]) + "{"
                i = j + 2
                continue
            k = template.find("}", j)
            parts += [self.q(text + self.plain(template[i:j])), self.path(template[j + 1:k].split("."))]
            text, i = "", k + 1
        parts.append(self.q(text + self.plain(template[i:])))
        return " + ".join(p for p in parts if p != '""') or '""'
