"""any and all, as C++ over the generated store."""
from __future__ import annotations

from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.expressions import Expressions
from driftdomain.ir.names import Names


class Quantifiers:
    """A quantifier as an immediately called lambda over one loop, as the engine's Evaluator evaluates it: over every
    instance of a kind, or the members of a collection (a ref's instances, a list's values). `any` holds at the first
    member whose where holds; `all` fails at the first whose where does not; `count` counts the members whose where
    holds. A where that reads an absent value does not hold, for any of them (Evaluator::passes); a collection that
    reads one makes the whole expression absent."""

    QUANTIFIERS = ("any", "all", "first", "count")

    def __init__(self, expressions: Expressions):
        self.x: Expressions = expressions
        self.made = 0  # each quantifier's variable is its own, so one nested in another never shadows it
        from driftdomain.ir.keyed_any import KeyedAny

        self.keyed: KeyedAny = KeyedAny(expressions)

    def quantifier(self, e: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """The quantifier's C++ (a bool) and its type."""
        if e["quant"] not in self.QUANTIFIERS:
            raise ValueError(f"no quantifier {e['quant']}")
        self.made += 1
        var = f"q{self.made}_{Names.ident(e['var'])}"
        loop, kind = self.loop(e, env, domain, var)
        if e["quant"] == "any" and "in" not in e:  # through an index when the where ties o to what is outside
            loop = self.keyed.head(e, env, domain, var, kind, self.ok(var, kind)) or loop
        inner = dict(env)
        inner[e["var"]] = (var, kind)
        where = self.x.expr(e["where"], inner, domain)[0] if "where" in e else "true"
        if e["quant"] == "first":  # the first member whose where holds, absent when none does (Evaluator::firstIn)
            got = ("entity", kind) if isinstance(kind, str) else kind
            return (f"[&]() {{ {loop} {{ try {{ if ({where}) return {var}; }} catch (const drift::dd::store::Skip&) {{}} }} "
                    f"throw drift::dd::store::Skip{{}}; }}()"), got
        if e["quant"] == "count":  # how many members pass, one whose where reads an absent not among them (Evaluator::countIn)
            return (f"[&]() -> int {{ int n = 0; {loop} {{ try {{ if ({where}) ++n; }} catch (const drift::dd::store::Skip&) {{}} }} "
                    f"return n; }}()"), ("int",)
        if e["quant"] == "any":
            body, end = f"try {{ if ({where}) return true; }} catch (const drift::dd::store::Skip&) {{}}", "return false;"
        else:
            body, end = (f"try {{ if (!({where})) return false; }} catch (const drift::dd::store::Skip&) {{ return false; }}",
                         "return true;")
        return f"[&]() -> bool {{ {loop} {{ {body} }} {end} }}()", ("bool",)

    def loop(self, e: dict, env: dict, domain: str, var: str) -> tuple[str, object]:
        """The loop's head and what its variable is: a kind (an instance id) or a value's type."""
        if "in" not in e:
            kind = self.x.model.qualify(domain, e["entity"])
            return f"for (int {var} = 0; {var} < static_cast<int>(instances.size()); ++{var}) if ({self.ok(var, kind)})", kind
        return self.x.elements(e["in"], env, domain, var)

    def ok(self, var: str, kind: str) -> str:
        """C++ that holds when instance `var` is of the kind or descends from it."""
        return " || ".join(f"at({var}).kind == {self.x.members.kind_index(k)}" for k in self.x.model.concrete(kind)) or "false"

    def element(self, list_type: str) -> tuple:
        """The type of a list's members: a primitive's; a list of records is refused."""
        name = self.element_name(list_type)
        if CppTypes.records(name):  # a record, as written
            return ("json",)
        if name not in self.x.PRIMITIVE_TYPES:
            raise ValueError(f"a quantifier over a {list_type}: the generator ranges over a list of primitives only")
        return (self.x.PRIMITIVE_TYPES[name],)

    @staticmethod
    def element_name(list_type: str) -> str:
        """What a list type holds, as written (list<text> holds text); "" for a type family, which the generator does
        not resolve yet."""
        return list_type[list_type.index("<") + 1:-1].strip() if "<" in list_type else ""
