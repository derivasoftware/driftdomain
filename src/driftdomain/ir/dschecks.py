"""DsChecks: a module's checks as one class of ds's checker, in one walk of the model (DS-968)."""
from __future__ import annotations

import json
import re

from driftdomain.ir.dscycles import DsCycles
from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.dsexpressions import DsExpressions
from driftdomain.ir.dshelpers import DsHelpers
from driftdomain.ir.names import Names


class DsChecks:
    """The checks of the codes asked as one class in drift::ds::check. Its one public member,
    `run(const Context& context, std::vector<drift::core::finding::Finding>& out)`, walks `context.model().entities()`
    once (an expected entity is none) and hands each entity to the checks of its kind; each check is a private
    static member over that one entity, named by its code's words after the severity (W-REQ-NO-VERIFICATION is
    reqNoVerification; a code of several checks numbers them in the domain's order, parentIgnored1, DS-1028),
    reporting with `context.metamodel().finding(Code, message, location, subject)`. A field
    the `where` does not read is read after it holds; the ids a check reads through a ref are gathered once, before
    the walk, as views into the model's own relations (nothing copied) in a hash set reserved to their count, so
    each lookup is constant and nothing grows faster than the model. A code the domain has no check for, or whose check the
    generator cannot translate, is refused."""

    FINDING = "std::vector<drift::core::finding::Finding>& out"
    TAKEN = {"context", "index", "out", "model", "entry", "e", "relation", "absent", "held", "found"}  # the names the generated members declare
    MODEL = {"identity": "Identity", "spelling": "Spelling", "idea": "WrittenType"}  # ds's model headers a use needs beside the Metamodel

    def __init__(self, domain: DsDomain, name: str, module: str | None = None):
        self.domain: DsDomain = domain
        self.name: str = name
        self.module: str | None = module  # a code's checks are those over this module's kinds; None, all (DS-1031)
        self.uses: set = set()  # what the checks written so far need beside them: "pieces", "regex" (DS-1029)
        self.fields: set = set()  # the fields the checks read, by name (DS-1070)

    @staticmethod
    def member(code: str) -> str:
        words = code.lower().split("-")[1:]
        return words[0] + "".join(w.capitalize() for w in words[1:])

    def checks_of(self, code: str) -> list[tuple[str, dict]]:
        """The code's checks in the domain's order, each with its member's name; one alone keeps the code's."""
        found = [c for c in self.domain.domain["checks"] if c["code"] == code and self.within(c)]
        if not found:
            raise ValueError(f"the domain has 0 checks of {code}")
        name = self.member(code)
        if len(found) == 1:
            return [(name, self.checked(code, found[0]))]
        return [(f"{name}{i}", self.checked(code, c)) for i, c in enumerate(found, 1)]

    def within(self, c: dict) -> bool:
        """Whether the check is over a kind of the module asked, or a base of one: W-FIELD-UNKNOWN is checked in every
        module (DS-1031), a check over a base in the module of the kinds descending from it (DS-1032)."""
        return self.module is None or bool(self.domain.kinds(self.over(c), self.module))

    @staticmethod
    def over(c: dict) -> str:
        """The entity the check is over: its first binding's, or the one whose cycles it binds (DS-1051)."""
        first = c.get("for", [{}])[0]
        return first.get("entity") or first.get("cycles", {}).get("entity", "")

    def checked(self, code: str, c: dict) -> dict:
        """The check, refused when it binds other than one entity of ds by a name of its own, and after it, at most the
        fields that entity writes and its kind does not declare (k in unknown(x), DS-1031)."""
        if DsCycles.binds(c):  # the cycles of a ref: ds's walk (DS-1051)
            return DsCycles(self.domain, self.name).checked(c)
        bound = c.get("for", [])
        if self.chained(c):
            self.chain(code, c)  # each binding after the first held by an earlier one (DS-958): refused, named, if not
        elif not 1 <= len(bound) <= 2 or "entity" not in bound[0] or \
                (len(bound) == 2 and not (self.unknown(bound) or self.holding(c) is not None)):
            raise ValueError(f"{code} binds other than one entity: ds checks have no such form")
        if c["for"][0]["var"] in self.TAKEN:
            raise ValueError(f"{code} binds {c['for'][0]['var']}, a name the generated member takes")
        if not self.domain.kinds(c["for"][0]["entity"]):
            raise ValueError(f"{code} is over {c['for'][0]['entity']}, which is no kind of ds nor a base of one")
        return c

    def holding(self, c: dict) -> tuple[str, dict, str] | None:
        """m in c.R, c the first binding and R a ref of its entity to one entity of the domain, a kind of ds or a base
        of several (calls -> common.callable, DS-1063): (m, R, the entity it reaches) (DS-1049)."""
        bound = c["for"]
        path = bound[1].get("in", {}).get("path", []) if len(bound) == 2 else []
        if len(path) != 2 or path[0] != bound[0]["var"]:
            return None
        ref = self.domain.member(bound[0].get("entity", ""), "refs", path[1])
        targets = self.domain.targets(ref) if ref is not None else []
        if len(targets) != 1 or not self.domain.kinds(targets[0]):
            return None
        return bound[1]["var"], ref, targets[0]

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
            if var in env or var in self.TAKEN:
                raise ValueError(f"{code} binds {var}, a name the generated member takes")
            path, args = inner.get("path", []), inner.get("args", [])
            if len(path) == 2 and path[0] in env:
                ref = self.domain.member(env[path[0]], "refs", path[1])
                targets = self.domain.targets(ref) if ref is not None else []
                if len(targets) != 1 or not self.domain.kinds(targets[0]):
                    raise ValueError(f"{code} binds {var} in {'.'.join(path)}: ds checks hold a member by a ref to one kind")
                steps.append((var, "held", (path[0], ref), targets[0]))
                env[var] = targets[0]
                continue
            holder = args[0].get("path", []) if inner.get("call") == "member" and len(args) == 2 else []
            named = args[1].get("path", []) if len(holder) == 2 else []
            if holder[1:] != ["inherits"] or holder[0] not in env or len(named) != 1 or named[0] not in env or \
                    self.domain.kind(env[holder[0]]) != "Class":
                raise ValueError(f"{code} binds {var} in {json.dumps(inner)[:60]}: ds checks have no such binding")
            steps.append((var, "member", (holder[0], named[0]), self.declared(code, c, var, env[holder[0]])))
            env[var] = steps[-1][3]
        return steps

    def declared(self, code: str, c: dict, var: str, holder: str) -> str:
        """The entity a member binding's var is: the one of the holder's members whose kind the where names,
        kind(m) == "<kind>" alone or in an and; Resolver::member gives a member of any kind, the where keeps one."""
        def kinds(e: dict) -> list[str]:
            if e.get("op") == "and":
                return kinds(e["l"]) + kinds(e["r"])
            left, right = e.get("l", {}), e.get("r", {})
            if e.get("op") == "==" and left.get("call") == "kind" and left.get("args") == [{"path": [var]}] and \
                    isinstance(right.get("lit"), str):
                return [right["lit"]]
            return []
        said = kinds(c.get("where") or {})
        held = [t for r in self.domain.members(holder, "refs") if r.get("base") == "contains" for t in self.domain.targets(r)]
        found = [t for t in held if said and (self.domain.kind(t) or "").lower() == said[0].replace("-", "")]
        if len(said) != 1 or len(found) != 1:
            raise ValueError(f"{code} binds {var} by member(): its where names its kind, kind({var}) == \"<kind>\", one "
                             f"its holder declares")
        return found[0]

    def nested(self, code: str, c: dict, member: str) -> tuple[str, str, dict]:
        """A chain's check (DS-958): the first binding's fields, then a loop per held binding over the holder's members,
        from the index made once (DS-1049), and for a member binding ds's Resolver::member, none skipping the binding;
        each binding's fields read once it is bound, the where and the report in the innermost."""
        var = c["for"][0]["var"]
        steps = self.chain(code, c)
        x = DsExpressions(self.domain, {var: c["for"][0]["entity"], **{v: e for v, _, _, e in steps}})
        x.diagram_names = code in self.domain.diagram_name_codes
        bound = [var] + [v for v, _, _, _ in steps]
        at, about = (self.bound(code, c, k, bound) for k in ("place", "subject"))
        x.assure(c.get("where"))
        where = x.expr(c["where"]) if c.get("where") else None
        values = {self.named(code, n, x): x.value(e) for n, e in c.get("values", {}).items()}
        broken = self.broken(c, x)
        message = x.message(c["message"])
        if x.absent or x.wholes or x.lists:
            raise ValueError(f"{code} reads, under a chain of bindings, a value that may be absent, a number or a list: "
                             "ds checks have no such form")
        self.uses |= x.uses
        self.fields |= x.fields
        reads: dict = {**x.sets, **{n: ("closure", spec) for n, spec in x.closures.items()}}
        said = (f"  if (!{self.bare(where)}) continue;\n" if where else "") + \
            self.report(code, var, None, values, broken, message, False, at, about)
        for i in range(len(steps) - 1, -1, -1):
            v, how, of, entity = steps[i]
            # what skips: the next member in the loop this binding is in, or, in none, the whole check
            outer = next((w for w, h, _, _ in reversed(steps[:i]) if h == "held"), None)
            skip = "continue" if outer is not None else "return"
            if how == "member":
                said = (f"  const model::Entity* {v}_found = context.resolver().member({of[0]}.id, {of[1]}.name);\n"
                        f"  if ({v}_found == nullptr) {skip};  // no member of that name: no finding\n"
                        f"  const model::Entity& {v} = *{v}_found;\n"
                        + "".join(self.read(n, *r, skip) for n, r in x.reads.items() if r[0] == v) + said)
                continue
            said = "".join(self.read(n, *r, "continue") for n, r in x.reads.items() if r[0] == v) + said
            inner = "".join("  " + line + "\n" for line in said.splitlines())
            name = f"{of[1]['name'].replace('-', '_')}_held"
            self.uses.add("held")
            reads[name] = ("members", (self.kept(of[1]), tuple(self.domain.kinds(entity))))
            said = (f"  const auto {v}_holds = {name}.find({of[0]}.id);\n"
                    f"  if ({v}_holds == {name}.end()) {skip};  // it holds none\n"
                    f"  for (const model::Entity* {v}_found : {v}_holds->second) {{\n    const model::Entity& {v} = *{v}_found;\n"
                    f"{inner}  }}\n")
        if not any(h == "held" for _, h, _, _ in steps) and where:
            said = said.replace(f"  if (!{self.bare(where)}) continue;\n", f"  if (!{self.bare(where)}) return;\n", 1)
        body = self.statics(x) + "".join(self.read(n, *r) for n, r in x.reads.items() if r[0] == var)
        body += said
        params = self.parameters(var, reads)
        return (f"  /// {code}\n  static void {member}({params});\n",
                f"// {code}\nvoid {self.name}::{member}({params}) {{\n{body}}}\n", reads)

    @staticmethod
    def bound(code: str, c: dict, key: str, bound: list) -> str:
        """The variable a chain's finding is about (subject) or placed at (place): any it binds (DS-958)."""
        path = c.get(key, {"path": [bound[0]]}).get("path", [])
        if len(path) != 1 or path[0] not in bound:
            raise ValueError(f"{code} {'reports' if key == 'subject' else 'is placed'} at {json.dumps(c.get(key))[:60]}: "
                             "ds checks name a variable they bind")
        return path[0]

    @staticmethod
    def unknown(bound: list) -> bool:
        """Whether the second binding is k in unknown(x), x the first (DS-1031)."""
        inner = bound[1].get("in", {})
        return inner.get("call") == "unknown" and inner.get("args") == [{"path": [bound[0]["var"]]}]

    @staticmethod
    def bare(cond: str) -> str:
        """A condition as an if writes it: in one pair of parentheses."""
        depth = 0
        for i, ch in enumerate(cond):
            depth += {"(": 1, ")": -1}.get(ch, 0)
            if depth == 0 and i < len(cond) - 1:
                return f"({cond})"
        return cond if cond.startswith("(") else f"({cond})"

    @staticmethod
    def read(name: str, var: str, key: str, default: str | None, skip: str = "return") -> str:
        at = f"{name}_at"
        line = f"  const auto {at} = {var}.fields.find({key});\n"
        if default is None:
            return line + f"  if ({at} == {var}.fields.end()) {skip};  // absent: the binding is skipped\n" \
                          f"  const std::string& {name} = {at}->second;\n"
        return line + f"  const std::string& {name} = {at} == {var}.fields.end() ? {default} : {at}->second;\n"

    SET = "const std::unordered_set<std::string_view>&"
    HELD = "const std::unordered_map<std::string_view, std::vector<const model::Entity*>>&"

    def parameters(self, var: str, reads: dict) -> str:
        """The check's parameters: each set it reads, and each holder's members by id (DS-1049), in name order."""
        held = "".join(f"{self.HELD if reads[n][0] == 'members' else self.SET} {n}, " for n in sorted(reads))
        return f"const Context& context, {held}const model::Entity& {var}, {self.FINDING}"

    def functions(self, code: str) -> list[tuple[str, str, str, dict, str]]:
        """Per check of the code: (its member, declaration, definition, the sets it reads, the kinds it is asked of)."""
        return [(member, *self.function(code, c, member), [] if DsCycles.binds(c) else self.domain.kinds(c["for"][0]["entity"], self.module))
                for member, c in self.checks_of(code)]

    def function(self, code: str, c: dict, member: str) -> tuple[str, str, dict]:
        """(its declaration, its definition, the sets it reads: name -> (relation kind, end)); a cycle check reads none,
        its walk is called once by run() (DS-1051)."""
        if DsCycles.binds(c):
            self.uses.add("cycles")
            return (*DsCycles(self.domain, self.name).function(code, c, member), {member: ("cycles", c["for"][0]["cycles"]["ref"])})
        if self.chained(c):
            return self.nested(code, c, member)
        var = c["for"][0]["var"]
        holding = self.holding(c)
        x = self.expressions(code, c, holding)
        at = self.placed(code, c, holding)
        about = self.subject(code, c, holding)
        over = self.named(code, c["for"][1]["var"], x) if len(c["for"]) == 2 and holding is None else None
        x.assure(c.get("where"))
        where = x.expr(c["where"]) if c.get("where") else None
        first = dict(x.reads)
        values = {self.named(code, n, x): x.value(e) for n, e in c.get("values", {}).items()}
        broken = self.broken(c, x)
        message = x.message(c["message"])
        later, inner = self.later(x.reads, first, holding)
        if x.absent and over:
            raise ValueError(f"{code} may be absent under a binding over unknown: ds checks have no such form")
        self.uses |= x.uses
        # a check over the fields no kind declares reads none a step writes: every field a step of ds writes is one the
        # metamodel declares, derived (Metamodel::derived, FieldSource::Derived), so it needs none of them (DS-1106)
        self.fields |= x.fields
        body = self.statics(x)
        body += "".join(self.read(n, *r) for n, r in first.items())
        body += self.whole(code, x, set(first), var)
        before, member_where = self.wheres(c, where, holding)
        body += f"  if (!{self.bare(before)}) return;\n" if before else ""
        body += "".join(self.read(n, *r) for n, r in later.items())
        body += self.whole(code, x, set(later), var)
        body += "".join(f"  const std::set<std::string> {n} = parts({t}, {json.dumps(sep)});  // made once\n"
                        for n, (t, sep) in x.lists.items())
        reads = {**x.sets, **{n: ("closure", spec) for n, spec in x.closures.items()}}
        body += self.held(holding, var, inner, self.report(code, var, over, values, broken, message, x.absent, at, about), reads,
                          member_where)
        params = self.parameters(var, reads)
        return (f"  /// {code}\n  static void {member}({params});\n",
                f"// {code}\nvoid {self.name}::{member}({params}) {{\n{body}}}\n", reads)

    def expressions(self, code: str, c: dict, holding: tuple | None) -> DsExpressions:
        """The check's expressions over its first binding and the member a member binding binds (DS-1049)."""
        x = DsExpressions(self.domain, {c["for"][0]["var"]: c["for"][0]["entity"]})
        if holding is not None:
            x.env[holding[0]] = holding[2]
        x.diagram_names = code in self.domain.diagram_name_codes
        return x

    @staticmethod
    def later(reads: dict, first: dict, holding: tuple | None) -> tuple[dict, dict]:
        """The reads after the where's: the subject's, then a member's, read in the member's loop (DS-1049)."""
        member = holding[0] if holding is not None else None
        after = {n: r for n, r in reads.items() if n not in first}
        return {n: r for n, r in after.items() if r[0] != member}, {n: r for n, r in after.items() if r[0] == member}

    def held(self, holding: tuple | None, var: str, inner: dict, said: str, reads: dict, where: str | None = None) -> str:
        """The report, under a member binding in the loop over the members, with the members' index among the reads;
        a where that reads the member skips the members it does not hold of (DS-1063)."""
        if holding is None:
            return said
        name = f"{holding[1]['name'].replace('-', '_')}_held"
        self.uses.add("held")
        reads[name] = ("members", (self.kept(holding[1]), tuple(self.domain.kinds(holding[2]))))
        test = f"  if (!{self.bare(where)}) continue;\n" if where else ""
        return self.loop(name, var, holding[0], "".join(self.read(n, *r, "continue") for n, r in inner.items()) + test + said)

    @staticmethod
    def whole(code: str, x: DsExpressions, names: set, var: str) -> str:
        """Each int field among the reads, as the whole number its text writes: one that is not skips the binding, as
        absent, never throws (DS-1063); a member's int field is no form ds checks have yet."""
        out = ""
        for text, of in x.wholes.items():
            if text not in names:
                continue
            if of != var:
                raise ValueError(f"{code} reads {text} of a member as a number: ds checks have no such form")
            out += (f"  int {text}_n = 0;\n  {{\n"
                    f"    const auto parsed = std::from_chars({text}.data(), {text}.data() + {text}.size(), {text}_n);\n"
                    f"    if (parsed.ec != std::errc() || parsed.ptr != {text}.data() + {text}.size()) return;  "
                    f"// not a whole number: the binding is skipped, as absent\n  }}\n")
        return out

    @staticmethod
    def wheres(c: dict, where: str | None, holding: tuple | None) -> tuple[str | None, str | None]:
        """(the where tested before a member binding's loop, the one tested in it): in it when it reads the member,
        each member apart (DS-1063); before it otherwise."""
        if where is not None and holding is not None and DsChecks.mentions(c["where"], holding[0]):
            return None, where
        return where, None

    @staticmethod
    def mentions(e: object, var: str) -> bool:
        """Whether an expression reads var: a path from it, anywhere inside."""
        if isinstance(e, dict):
            if (e.get("path") or [None])[0] == var:
                return True
            return any(DsChecks.mentions(v, var) for v in e.values())
        if isinstance(e, list):
            return any(DsChecks.mentions(v, var) for v in e)
        return False

    @staticmethod
    def kept(ref: dict) -> str:
        """The relation ds keeps R as: contains for a member a class holds (its base, as MemberBinder relates them,
        DS-1049); R's own name for any other (calls, as BehaviourTyping::call relates a message to it, DS-1063)."""
        return "contains" if ref.get("base") == "contains" else ref["name"]

    @staticmethod
    def subject(code: str, c: dict, holding: tuple | None) -> str:
        """The variable the finding is about: the first binding's, or the member a check reports at (report at o,
        DS-1063)."""
        var = c["for"][0]["var"]
        path = c.get("subject", {"path": [var]}).get("path", [])
        if path == [var] or (holding is not None and path == [holding[0]]):
            return path[0]
        raise ValueError(f"{code} reports at {json.dumps(c['subject'])[:60]}: ds checks report at the first binding "
                         "or at a member it binds")

    @staticmethod
    def placed(code: str, c: dict, holding: tuple | None) -> str:
        """The variable whose place the finding is at: the subject's, or a member's the check places it at (DS-1049); a
        cycle's closing edge is a cycle binding's place, written by DsCycles (DS-1051)."""
        var = c["for"][0]["var"]
        if "place" not in c:
            return var
        path = c["place"].get("path", [])
        if path == [var] or (holding is not None and path == [holding[0]]):
            return path[0]
        raise ValueError(f"{code} is placed at {json.dumps(c['place'])[:60]}: ds checks place a finding at its subject "
                         "or at a member it binds; closing(c) places only a cycle binding's (DS-1051)")

    @staticmethod
    def loop(name: str, var: str, member: str, said: str) -> str:
        """The check over each member var holds by the ref, from the holders' index made once (DS-1049)."""
        inner = "".join("  " + line + "\n" for line in said.splitlines())
        return (f"  const auto held = {name}.find({var}.id);\n  if (held == {name}.end()) return;  // it holds none\n"
                f"  for (const model::Entity* found : held->second) {{\n    const model::Entity& {member} = *found;\n"
                f"{inner}  }}\n")

    @staticmethod
    def statics(x: DsExpressions) -> str:
        """The constants the check reads, each made once: keys, regexes, an enum's values (DS-1033); and, when a value
        may be absent, whether it is."""
        out = "".join(f"  static const std::string {k}({json.dumps(t)});\n" for k, t in sorted(x.keys.items()))
        out += "".join(f"  static const std::regex {k}({json.dumps(t, ensure_ascii=False)});  // built once\n"
                       for k, t in sorted(x.patterns.items()))
        out += "".join(f"  static const std::vector<std::string> {k} = {{{', '.join(json.dumps(v) for v in vs)}}};  // made once\n"
                       for k, vs in sorted(x.members.items()))
        return out + ("  bool absent = false;  // a value read of none: the binding says nothing\n" if x.absent else "")

    def named(self, code: str, name: str, x: DsExpressions) -> str:
        """A text the check names, a binding over unknown(x) or a value, as a C++ local of its name (DS-1031)."""
        if name in self.TAKEN or name in x.env or name in x.texts or name == "field":
            raise ValueError(f"{code} names {name}, a name the generated member takes")
        x.texts[name] = name
        return name

    def broken(self, c: dict, x: DsExpressions) -> str | None:
        """The condition a binding breaks the check by; None when it has no assertion and every binding is said."""
        if "assert" not in c:
            return None
        cond = x.expr(c["assert"]["expr"])
        return cond if c["assert"]["mode"] == "never" else f"!({cond})"

    def report(self, code: str, var: str, over: str | None, values: dict, broken: str | None, message: str,
               absent: bool = False, at: str | None = None, about: str | None = None) -> str:
        """The finding, for each field var writes that its kind does not declare when the check binds them (DS-1031);
        none when a value read is absent (DS-1033)."""
        pad = "    " if over else "  "
        said = (f"{pad}{'if (!absent) ' if absent else ''}out.push_back(context.metamodel().finding(model::Code::{code.replace('-', '_')}, "
                f"{message}, {at or var}.location, {about or var}.id));\n")
        read = {n for n in values if broken and re.search(rf"\b{n}\b", broken)}  # built before the test that reads them
        before = "".join(f"{pad}const auto& {n} = {e};\n" for n, e in values.items() if n in read)
        after = "".join(f"{pad}const auto& {n} = {e};\n" for n, e in values.items() if n not in read)
        if broken and after:  # the rest only when the check is broken
            inner = "".join("  " + line + "\n" for line in (after + said).splitlines())
            said = f"{pad}if {self.bare(broken)} {{\n{inner}{pad}}}\n"
        elif broken:
            said = f"{pad}if {self.bare(broken)}\n  {said}"
        else:
            said = after + said
        said = before + said
        if not over:
            return said
        return (f"  for (const auto& field : {var}.fields) {{\n"
                f"    if (context.metamodel().fieldOf({var}.kind, field.first) != nullptr) continue;  // declared\n"
                f"    const std::string& {over} = field.first;\n{said}  }}\n")

    def run(self, made: list[tuple[str, dict, str]]) -> str:
        """The one walk: the sets the checks read made first, then each entity to the checks of its kind, in the
        order the codes are asked and each code's checks in the domain's; a check over a base, under each kind it is
        asked of (DS-1032). `made`: (member, its sets, its kinds)."""
        by_kind: dict = {}
        for member, sets_of, kinds in made:
            for kind in kinds:
                by_kind.setdefault(kind, []).append((member, sets_of))
        cases = "".join(f"      case model::Kind::{kind}:\n" + "".join(
            f"        {member}(context, {''.join(n + ', ' for n in sorted(sets_of))}e, out);\n" for member, sets_of in ms)
            + "        break;\n" for kind, ms in by_kind.items())
        every = self.every(made)
        closures = {n: v[1] for n, v in every.items() if v[0] == "closure"}
        holders = {n: v[1] for n, v in every.items() if v[0] == "members"}
        sets = {n: v for n, v in every.items() if v[0] not in ("closure", "members", "cycles")}
        for spec in closures.values():
            sets.update(dict(spec[7]))
        kinds = "".join(f"  static const std::string k{Names.pascal(kind)}({json.dumps(kind)});\n"
                        for kind in sorted({kind for kind, _ in sets.values()} | {spec[1] for spec in closures.values()}
                                           | {kind for kind, _ in holders.values()}))
        made = kinds + "".join(
            f"  std::unordered_set<std::string_view> {n};\n  std::size_t {n}_count = 0;\n"
            f"  index.visitOfKind(k{Names.pascal(kind)}, [&{n}_count](const model::Relation&) {{ ++{n}_count; }});\n"
            f"  {n}.reserve({n}_count);  // made once, never rehashed\n"
            f"  index.visitOfKind(k{Names.pascal(kind)}, [&{n}](const model::Relation& relation) {{ {n}.insert(relation.{end}); }});\n"
            for n, (kind, end) in sorted(sets.items()))
        made += "".join(self.closure(n, spec) for n, spec in sorted(closures.items()))
        made += "".join(self.holders(n, kind, targets) for n, (kind, targets) in sorted(holders.items()))
        walks = DsCycles.calls(every)  # each cycle check walked once, before the entities (DS-1051)
        made += walks
        index = "  const model::Index index = model.index();\n" if any((sets, closures, holders, walks)) else ""
        return (f"void {self.name}::run(const Context& context, {self.FINDING}) {{\n  const model::Model& model = context.model();\n"
                f"{index}{made}  for (const auto& entry : model.entities()) {{\n    const model::Entity& e = entry.second;\n"
                f"    if (e.expected) continue;\n    switch (e.kind) {{\n{cases}      default:\n        break;\n    }}\n  }}\n}}\n")

    def every(self, made: list) -> dict:
        """Every set the checks read, each name once: name -> (how it is made, what it is made of)."""
        every: dict = {}
        for _, sets_of, _ in made:
            for n, v in sets_of.items():
                if every.setdefault(n, v) != v:
                    raise ValueError(f"two checks of {self.name} read {n} as two different sets")
        return every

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
        return sorted(step for step, made in self.domain.steps.items()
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

    @staticmethod
    def holders(name: str, kind: str, targets: tuple) -> str:
        """Each holder's members by R, the relation ds keeps R as (its base: contains), made once per walk: one pass
        over that relation's own, each member found by its id and kept when of R's kind (DS-1049)."""
        return (f"  std::unordered_map<std::string_view, std::vector<const model::Entity*>> {name};  // made once: each holder's\n"
                f"  index.visitOfKind(k{Names.pascal(kind)}, [&model, &{name}](const model::Relation& relation) {{\n"
                f"    const model::Entity* member = model.find(relation.to);\n"
                f"    if (member != nullptr && ({' || '.join(f'member->kind == model::Kind::{t}' for t in targets)})) {name}[relation.from].push_back(member);\n"
                f"  }});\n")

    @staticmethod
    def closure(name: str, spec: tuple) -> str:
        """The set any(s in closure(x.R) where W(s)) reads, made once per walk (DS-1030): R's relations indexed once by
        the end a step back starts at, then one pass backwards from every s where W holds, each id once (a cycle ends):
        the ids reached are those from which such an s is reached at one step or more."""
        target, kind, key, value, var, where, keys, _ = spec
        statics = "".join(f"    static const std::string {k}({json.dumps(t)});\n" for k, t in keys)
        if not target:  # any(s in x.R where W(s)): one step, no seed kind (DS-1108); key is x's end, value s's
            return (f"  std::unordered_set<std::string_view> {name};  // made once: the ids one {kind} relates to one where it holds\n"
                    f"  {{\n{statics}    const auto holds = [&](const model::Entity& {var}) {{ return {where}; }};\n"
                    f"    index.visitOfKind(k{Names.pascal(kind)}, [&](const model::Relation& relation) {{\n"
                    f"      const model::Entity* {var} = model.find(relation.{value});\n"
                    f"      if ({var} != nullptr && holds(*{var})) {name}.insert(relation.{key});\n"
                    f"    }});\n  }}\n")
        return (f"  std::unordered_set<std::string_view> {name};  // made once: the ids that reach, along {kind}, one where it holds\n"
                f"  {{\n    std::unordered_map<std::string_view, std::vector<std::string_view>> back;\n"
                f"    std::size_t back_count = 0;\n"
                f"    index.visitOfKind(k{Names.pascal(kind)}, [&back_count](const model::Relation&) {{ ++back_count; }});\n"
                f"    back.reserve(back_count);\n"
                f"    index.visitOfKind(k{Names.pascal(kind)}, [&back](const model::Relation& relation) {{ back[relation.{key}].push_back(relation.{value}); }});\n"
                f"{statics}    const auto holds = [&](const model::Entity& {var}) {{ return {where}; }};\n"
                f"    std::vector<std::string_view> todo;\n"
                f"    for (const auto& seed : model.entities())\n"
                f"      if (seed.second.kind == model::Kind::{target} && holds(seed.second)) todo.push_back(seed.second.id);\n"
                f"    while (!todo.empty()) {{\n      const std::string_view reached = todo.back();\n      todo.pop_back();\n"
                f"      const auto up = back.find(reached);\n      if (up == back.end()) continue;\n"
                f"      for (const std::string_view from : up->second)\n"
                f"        if ({name}.insert(from).second) todo.push_back(from);  // each id once: a cycle ends\n"
                f"    }}\n  }}\n")

    def header(self, codes: list[str], path: str) -> str:
        guard = path.replace("drift/ds/", "driftspec/", 1).upper().replace("/", "_").replace(".", "_")  # ds's own guards
        members = "".join(f[1] for code in codes for f in self.functions(code))
        helpers = DsHelpers(self.uses)
        members += helpers.declarations()
        held = ["unordered_map"] if "held" in self.uses else []  # a member binding's index (DS-1049)
        std = "".join(f"#include <{h}>\n" for h in sorted({"string", "string_view", "unordered_set", "vector", *held, *helpers.headers()}))
        return (f"#ifndef {guard}\n#define {guard}\n\n{std}\n#include \"drift/core/finding/Finding.hpp\"\n"
                f"#include \"drift/ds/check/Context.hpp\"\n#include \"drift/ds/model/Index.hpp\"\n#include \"drift/ds/model/Model.hpp\"\n\n"
                f"namespace drift {{\nnamespace ds {{\nnamespace check {{\n\n"
                f"/// Checks generated from the driftspec domain's .dd: every code asked, in one walk of the model.\n"
                f"class {self.name} {{\n public:\n  static void run(const Context& context, {self.FINDING});\n"
                f"  /// The ds steps whose relations these checks read: a step that runs them needs them first.\n"
                f"  static std::vector<std::string> needs();\n\n private:\n"
                f"{members}}};\n\n}}  // namespace check\n}}  // namespace ds\n}}  // namespace drift\n\n#endif  // {guard}\n")

    def source(self, codes: list[str], header: str) -> str:
        made = [f for code in codes for f in self.functions(code)]
        functions = "\n".join(definition for _, _, definition, _, _ in made)
        functions += DsHelpers(self.uses).definitions(self.name)
        needs = {"regex": ["regex"], "closure": ["string_view", "unordered_map"], "members": ["algorithm", "vector"],
                 "held": ["unordered_map", "vector"],
                 "params": ["algorithm"],
                 "idea": ["algorithm", "cctype"],
                 "whole": ["charconv", "system_error"],
                 "cycles": list(DsCycles.HEADERS),
                 "parts": ["set"]}
        includes = "".join(f"#include <{h}>\n" for h in sorted(["cstddef", "string"] + [
            h for use in sorted(self.uses) for h in needs.get(use, [])]))
        run = self.run([(member, sets, kind) for member, _, _, sets, kind in made])
        steps = ", ".join(json.dumps(s) for s in self.needs(self.every([(m, sets, k) for m, _, _, sets, k in made])))
        run += f"\nstd::vector<std::string> {self.name}::needs() {{ return {{{steps}}}; }}\n"
        model = "".join(f"#include \"drift/ds/model/{h}.hpp\"\n" for h in sorted(
            {"Metamodel"} | {self.MODEL[use] for use in self.uses if use in self.MODEL}))
        return (f"#include \"{header}\"\n\n{includes}\n{model}\n"
                f"namespace drift {{\nnamespace ds {{\nnamespace check {{\n\n{run}\n{functions}\n"
                f"}}  // namespace check\n}}  // namespace ds\n}}  // namespace drift\n")
