"""DsChain: a check whose bindings chain, each held by an earlier one, as nested loops over ds's model (DS-958)."""
from __future__ import annotations

import json

from driftdomain.ir.dschecks import DsChecks
from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.dsexpressions import DsExpressions


class DsChain:
    """A chain's check, for the DsChecks that writes it (DS-958, DS-1131): its bindings after the first, each held by an
    earlier one, read as steps, and written as a loop per held binding over the holder's members, from the index made
    once (DS-1049), and, for a member binding, ds's Resolver::member, none skipping the binding."""

    def __init__(self, checks: DsChecks):
        self.checks: DsChecks = checks
        self.domain: DsDomain = checks.domain

    @staticmethod
    def chained(c: dict) -> bool:
        """Whether the check binds a chain (DS-958): three bindings or more, or a member found by its name; one or two
        of the other forms keep their own writing (DS-1031, DS-1049), so what ds generates of them stays as it is."""
        bound = c.get("for", [])
        return len(bound) >= 3 or (len(bound) == 2 and bound[1].get("in", {}).get("call") == "member")

    def chain(self, code: str, c: dict) -> list[tuple[str, str, tuple, str]]:
        """The bindings after the first, in order, each held by an earlier one (DS-958): (var, how, of, its entity).
        `held`: v in x.R, R a ref of x's entity to one entity of the domain, a kind of ds or a base of several, of being
        (x, R) (as DS-1049's member binding, from any earlier binding); `member`: m in member(x.inherits, o), the member
        of x's class named as o is, its own or the nearest base's, or its one overload, ds's Resolver::member, of being
        (x, o), its entity the one of x's members the where names by kind(m) == "<kind>". Any other is refused, named."""
        bound = c["for"]
        if "entity" not in bound[0]:
            raise ValueError(f"{code} binds other than one entity first: ds checks have no such form")
        env = {bound[0]["var"]: bound[0]["entity"]}
        steps = []
        for b in bound[1:]:
            var, inner = b.get("var", ""), b.get("in", {})
            if var in env or var in self.checks.TAKEN:
                raise ValueError(f"{code} binds {var}, a name the generated member takes")
            step = self.held(code, var, inner, env) or self.member(code, c, var, inner, env)
            steps.append(step)
            env[var] = step[3]
        return steps

    def held(self, code: str, var: str, inner: dict, env: dict) -> tuple[str, str, tuple, str] | None:
        """v in x.R, x bound before: the held step, refused, named, when R reaches other than one entity; else None."""
        path = inner.get("path", [])
        if len(path) != 2 or path[0] not in env:
            return None
        ref = self.domain.member(env[path[0]], "refs", path[1])
        targets = self.domain.targets(ref) if ref is not None else []
        if len(targets) != 1 or not self.domain.kinds(targets[0]):
            raise ValueError(f"{code} binds {var} in {'.'.join(path)}: ds checks hold a member by a ref to one kind")
        return var, "held", (path[0], ref), targets[0]

    def member(self, code: str, c: dict, var: str, inner: dict, env: dict) -> tuple[str, str, tuple, str]:
        """m in member(x.inherits, o), x a class and o bound before: the member step; any other binding is refused."""
        args = inner.get("args", [])
        holder = args[0].get("path", []) if inner.get("call") == "member" and len(args) == 2 else []
        named = args[1].get("path", []) if len(holder) == 2 else []
        if holder[1:] != ["inherits"] or holder[0] not in env or len(named) != 1 or named[0] not in env or \
                self.domain.kind(env[holder[0]]) != "Class":
            raise ValueError(f"{code} binds {var} in {json.dumps(inner)[:60]}: ds checks have no such binding")
        return var, "member", (holder[0], named[0]), self.declared(code, c, var, env[holder[0]])

    def declared(self, code: str, c: dict, var: str, holder: str) -> str:
        """The entity a member binding's var is: the one of the holder's members whose kind the where names,
        kind(m) == "<kind>" alone or in an and; Resolver::member gives a member of any kind, the where keeps one."""
        said = self.kinds(c.get("where") or {}, var)
        held = [t for r in self.domain.members(holder, "refs") if r.get("base") == "contains" for t in self.domain.targets(r)]
        found = [t for t in held if said and (self.domain.kind(t) or "").lower() == said[0].replace("-", "")]
        if len(said) != 1 or len(found) != 1:
            raise ValueError(f"{code} binds {var} by member(): its where names its kind, kind({var}) == \"<kind>\", one "
                             f"its holder declares")
        return found[0]

    @staticmethod
    def kinds(e: dict, var: str) -> list[str]:
        """The kinds a where names for var, kind(var) == "<kind>", alone or in an and, in their order."""
        if e.get("op") == "and":
            return DsChain.kinds(e["l"], var) + DsChain.kinds(e["r"], var)
        left, right = e.get("l", {}), e.get("r", {})
        if e.get("op") == "==" and left.get("call") == "kind" and left.get("args") == [{"path": [var]}] and \
                isinstance(right.get("lit"), str):
            return [right["lit"]]
        return []

    def nested(self, code: str, c: dict, member: str) -> tuple[str, str, dict]:
        """A chain's check (DS-958): the first binding's fields, then a loop per held binding, each binding's fields
        read once it is bound, the where and the report in the innermost."""
        checks = self.checks
        var = c["for"][0]["var"]
        steps = self.chain(code, c)
        x = DsExpressions(self.domain, {var: c["for"][0]["entity"], **{v: e for v, _, _, e in steps}})
        x.diagram_names = code in self.domain.diagram_name_codes
        bound = [var] + [v for v, _, _, _ in steps]
        at, about = (self.bound(code, c, k, bound) for k in ("place", "subject"))
        x.assure(c.get("where"))
        where = x.expr(c["where"]) if c.get("where") else None
        values = {checks.named(code, n, x): x.value(e) for n, e in c.get("values", {}).items()}
        broken = checks.broken(c, x)
        message = x.message(c["message"])
        if x.absent or x.wholes or x.lists:
            raise ValueError(f"{code} reads, under a chain of bindings, a value that may be absent, a number or a list: "
                             "ds checks have no such form")
        checks.uses |= x.uses
        checks.fields |= x.fields
        reads: dict = {**x.sets, **{n: ("closure", spec) for n, spec in x.closures.items()}}
        said = (f"  if (!{checks.bare(where)}) continue;\n" if where else "") + \
            checks.report(code, var, None, values, broken, message, False, at, about, checks.binds(code, c, bound))
        said = self.loops(steps, x, reads, said)
        if not any(h == "held" for _, h, _, _ in steps) and where:
            said = said.replace(f"  if (!{checks.bare(where)}) continue;\n", f"  if (!{checks.bare(where)}) return;\n", 1)
        body = checks.statics(x) + "".join(checks.read(n, *r) for n, r in x.reads.items() if r[0] == var) + said
        params = checks.parameters(var, reads)
        return (f"  /// {code}\n  static void {member}({params});\n",
                f"// {code}\nvoid {checks.name}::{member}({params}) {{\n{body}}}\n", reads)

    def loops(self, steps: list, x: DsExpressions, reads: dict, said: str) -> str:
        """The innermost said wrapped by each step, the last first: a member binding as Resolver::member, a held one as
        a loop over its holder's members, either skipping the next member of the loop it is in, or, in none, the check."""
        for i in range(len(steps) - 1, -1, -1):
            v, how, of, entity = steps[i]
            outer = next((w for w, h, _, _ in reversed(steps[:i]) if h == "held"), None)
            skip = "continue" if outer is not None else "return"
            if how == "member":
                said = (f"  const model::Entity* {v}_found = context.resolver().member({of[0]}.id, {of[1]}.name);\n"
                        f"  if ({v}_found == nullptr) {skip};  // no member of that name: no finding\n"
                        f"  const model::Entity& {v} = *{v}_found;\n"
                        + "".join(self.checks.read(n, *r, skip) for n, r in x.reads.items() if r[0] == v) + said)
            else:
                said = self.loop(v, of, entity, skip, x, reads, said)
        return said

    def loop(self, v: str, of: tuple, entity: str, skip: str, x: DsExpressions, reads: dict, said: str) -> str:
        """A held binding: a loop over what its holder holds by the ref, from the index made once (DS-1049)."""
        said = "".join(self.checks.read(n, *r, "continue") for n, r in x.reads.items() if r[0] == v) + said
        inner = "".join("  " + line + "\n" for line in said.splitlines())
        name = f"{of[1]['name'].replace('-', '_')}_held"
        self.checks.uses.add("held")
        reads[name] = ("members", (self.checks.kept(of[1]), tuple(self.domain.kinds(entity))))
        return (f"  const auto {v}_holds = {name}.find({of[0]}.id);\n"
                f"  if ({v}_holds == {name}.end()) {skip};  // it holds none\n"
                f"  for (const model::Entity* {v}_found : {v}_holds->second) {{\n    const model::Entity& {v} = *{v}_found;\n"
                f"{inner}  }}\n")

    @staticmethod
    def bound(code: str, c: dict, key: str, bound: list) -> str:
        """The variable a chain's finding is about (subject) or placed at (place): any it binds (DS-958)."""
        path = c.get(key, {"path": [bound[0]]}).get("path", [])
        if len(path) != 1 or path[0] not in bound:
            raise ValueError(f"{code} {'reports' if key == 'subject' else 'is placed'} at {json.dumps(c.get(key))[:60]}: "
                             "ds checks name a variable they bind")
        return path[0]
