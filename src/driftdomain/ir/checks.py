"""A domain's check as a member function of the generated store."""
from __future__ import annotations

import json

from driftdomain.ir.expressions import Expressions
from driftdomain.ir.joins import Joins
from driftdomain.ir.names import Names


class Checks:
    """One member per check: a loop per variable (over every instance of its kind, or over an index when an
    equality ties it to a variable already bound), then where, the assertion and the finding."""

    KEY_TYPES = {"text": "std::string", "int": "std::int64_t", "bool": "bool", "float": "double"}

    def __init__(self, expressions: Expressions):
        self.x: Expressions = expressions
        self.joins: Joins = Joins(expressions)

    def check(self, domain: str, c: dict, index: int) -> str:
        """The member check_<index>: the check `c` of `domain`."""
        env: dict = {}
        self.x.named.clear()  # a variable bound by a written name is so in its own check, not in the next (DS-1110)
        loops, closes, prelude = [], [], []
        indent = "  "
        names = {b["var"] for b in c["for"]}
        self.joins.pending = {b["var"]: self.x.model.qualify(domain, b["entity"]) for b in c["for"] if "entity" in b}
        for b in c["for"]:
            close = f"{indent}}}"
            if "groups" in b or "cycles" in b:
                loop, kind = self.grouped(domain, b, env, indent)
            elif "in" in b:
                loop, kind = self.element(domain, b, env, indent)
                close = f"{indent}}} }} catch (const drift::dd::store::Skip&) {{\n{indent}}}"  # an absent collection skips this binding
            else:
                loop, kind = self.loop(domain, c, index, b, env, names, indent, prelude), self.x.model.qualify(domain, b["entity"])
            loops.append(loop)
            env[b["var"]] = (f"v_{Names.ident(b['var'])}", kind)
            closes.insert(0, close)
            indent += "  "
        if c["for"]:
            env[""] = env[c["for"][0]["var"]]
        body = self.finding(domain, c, env, indent)
        return "\n".join([f"void Store::check_{index}() {{  // {c['code']}"] + prelude + loops + [body] + closes + ["}"])

    def ok(self, var: str, kind: str) -> str:
        """C++ that holds when the instance `var` is of the kind or descends from it."""
        return " || ".join(f"at({var}).kind == {self.x.members.kind_index(k)}" for k in self.x.model.concrete(kind)) or "false"

    def loop(self, domain: str, c: dict, index: int, b: dict, env: dict, names: set[str], indent: str,
             prelude: list[str]) -> str:
        """The loop of one variable: through a relation's index or a key index when it can, else every instance."""
        kind = self.x.model.qualify(domain, b["entity"])
        var = f"v_{Names.ident(b['var'])}"
        ok = self.ok(var, kind)
        walk = self.joins.walk_by_index(b["var"], c.get("where"), env) if env else None
        if not walk and env:
            walk = self.keyed(domain, c, index, b, env, names, prelude)
        if walk:
            # through the relation's index: only the instances the bound variable reaches (no n x n)
            return f"{indent}for (int {var} : {walk}) {{\n{indent}  if (!({ok})) continue;"
        return (f"{indent}for (int {var} = 0; {var} < static_cast<int>(instances.size()); ++{var}) {{\n"
                f"{indent}  if (!({ok})) continue;")

    def element(self, domain: str, b: dict, env: dict, indent: str) -> tuple[str, object]:
        """An element binding, `for x in <collection>`: the loop over its members (Expressions.elements) and what x is."""
        head, kind = self.x.elements(b["in"], env, domain, f"v_{Names.ident(b['var'])}")
        return f"{indent}try {{ {head} {{", kind

    def grouped(self, domain: str, b: dict, env: dict, indent: str) -> tuple[str, tuple]:
        """A group or cycle binding: its groups (Groups::of) or its cycles (Cycles::of) built, then the loop over them;
        the variable is a drift::dd::store::Group, its kind ("group" or "cycle", the members' kind)."""
        spec = b.get("groups") or b["cycles"]
        kind = self.x.model.qualify(domain, spec["entity"])
        var = f"v_{Names.ident(b['var'])}"
        if "cycles" in b:
            ref = self.x.model.ref(kind, spec["ref"])
            if not ref:
                raise ValueError(f"cycles over {kind}: it has no ref {spec['ref']}")
            built = (f"{indent}std::vector<int> of_{var};\n{indent}for (int m = 0; m < static_cast<int>(instances.size()); ++m) "
                     f"if ({self.ok('m', kind)}) of_{var}.push_back(m);\n"
                     f"{indent}for (const drift::dd::store::Group& {var} : "
                     f"drift::dd::store::Cycles(*this).of(of_{var}, {ref.table}, {json.dumps(ref.name)})) {{")
            return built, ("cycle", kind)
        member = f"m_{Names.ident(spec['member'])}"
        key = self.group_key(spec["by"], dict(env, **{spec["member"]: (member, kind)}), domain)
        built = (f"{indent}std::vector<drift::dd::store::Group> of_{var};\n"
                 f"{indent}{{\n{indent}  std::unordered_map<std::string, std::size_t> slot;\n"
                 f"{indent}  for (int {member} = 0; {member} < static_cast<int>(instances.size()); ++{member}) {{\n"
                 f"{indent}    if (!({self.ok(member, kind)})) continue;\n"
                 f"{indent}    std::string key;\n{indent}    try {{\n{indent}      key = {key};\n"
                 f"{indent}    }} catch (const drift::dd::store::Skip&) {{\n{indent}      continue;  // no key: in no group\n{indent}    }}\n"
                 f"{indent}    const auto it = slot.emplace(key, of_{var}.size());\n"
                 f"{indent}    if (it.second) of_{var}.push_back({{{member}, {{}}, {{}}}});\n"
                 f"{indent}    of_{var}[it.first->second].ids.push_back({member});\n"
                 f"{indent}    of_{var}[it.first->second].names.push_back(at({member}).name);\n{indent}  }}\n{indent}}}\n"
                 f"{indent}for (const drift::dd::store::Group& {var} : of_{var}) {{")
        return built, ("group", kind)

    def group_key(self, by: dict, env: dict, domain: str) -> str:
        """The text two members of one group share: an instance's id, or the value as a message writes it."""
        code, t = self.x.expr(by, env, domain)
        return f"std::to_string({code})" if t[0] == "entity" else self.x.text_of(code, t, domain)

    def subject(self, c: dict, env: dict, domain: str) -> str:
        """Who the finding is about (CheckRunner::subject): `report at` an entity, or a ref's owner; else the first
        binding, a group's or cycle's at. One that is no instance reports nothing."""
        first = env[c["for"][0]["var"]]
        if "subject" not in c:
            return f"{first[0]}.at" if isinstance(first[1], tuple) else first[0]
        path = c["subject"].get("path", [])
        bound = env.get(path[0]) if len(path) == 2 else None
        if bound and isinstance(bound[1], str) and "|" not in bound[1] and self.x.model.ref(bound[1], path[1]):
            return bound[0]
        code, t = self.x.expr(c["subject"], env, domain)
        if t[0] != "entity":
            raise ValueError(f"{c['code']}: report at a {t[0]}, which is no instance")
        return f"drift::dd::store::StoreBase::entity({code})" if code in self.x.named else code

    def keyed(self, domain: str, c: dict, index: int, b: dict, env: dict, names: set[str],
              prelude: list[str]) -> str | None:
        """An equality on a computed key: index this variable's instances by its key once (added to the prelude),
        and give the lookup of the bound side; None when no equality ties it, or its key has no C++ map type."""
        join = self.joins.hash_join(b["var"], c, [x for x in env if x], names)
        if not join:
            return self.shared(domain, c, index, b, env, names, prelude)
        mine, other = join
        kind = self.x.model.qualify(domain, b["entity"])
        var = f"v_{Names.ident(b['var'])}"
        kcode, ktype = self.x.expr(mine, {b["var"]: (var, kind), "": (var, kind)}, domain)
        ocode, _ = self.x.expr(other, env, domain)
        ctype = ktype[1].cpp if ktype[0] == "enum" else self.KEY_TYPES.get(ktype[0])
        if not ctype:
            return None
        idx = f"idx_{index}_{Names.ident(b['var'])}"
        prelude.append(f"  std::map<{ctype}, std::vector<int>> {idx};\n"
                       f"  for (int {var} = 0; {var} < static_cast<int>(instances.size()); ++{var}) {{\n"
                       f"    if (!({self.ok(var, kind)})) continue;\n    try {{ {idx}[{kcode}].push_back({var}); }} "
                       f"catch (const drift::dd::store::Skip&) {{}}\n  }}")
        return (f"[&]() -> const std::vector<int>& {{ static const std::vector<int> kNone; try {{ auto it = {idx}.find({ocode}); "
                f"return it == {idx}.end() ? kNone : it->second; }} catch (const drift::dd::store::Skip&) {{ return kNone; }} }}()")

    def shared(self, domain: str, c: dict, index: int, b: dict, env: dict, names: set[str],
               prelude: list[str]) -> str | None:
        """intersects(this variable's list, the bound side's): index each instance under every value of its list once
        (added to the prelude), and walk the union of the bound side's values' buckets, sorted, each once."""
        join = self.joins.shared_join(b["var"], c, [x for x in env if x], names)
        if not join:
            return None
        mine, other = join
        kind = self.x.model.qualify(domain, b["entity"])
        var = f"v_{Names.ident(b['var'])}"
        kcode, ktype = self.x.expr(mine, {b["var"]: (var, kind), "": (var, kind)}, domain)
        ocode, otype = self.x.expr(other, env, domain)
        element = "int" if ktype[0] == "set" else self.KEY_TYPES.get(
            self.x.quantifiers.element(ktype[1])[0]) if ktype[0] == "list" else None
        if not element or ktype[0] != otype[0]:
            return None
        idx = f"idx_{index}_{Names.ident(b['var'])}"
        each = kcode if str(ktype[1]).startswith("set<") else f"drift::dd::store::Values::unique({kcode})"  # once each
        prelude.append(f"  std::map<{element}, std::vector<int>> {idx};\n"
                       f"  for (int {var} = 0; {var} < static_cast<int>(instances.size()); ++{var}) {{\n"
                       f"    if (!({self.ok(var, kind)})) continue;\n    try {{ for (const auto& k : {each}) "
                       f"{idx}[k].push_back({var}); }} catch (const drift::dd::store::Skip&) {{}}\n  }}")
        return (f"[&]() {{ std::vector<int> out; try {{ for (const auto& k : {ocode}) {{ auto it = {idx}.find(k); "
                f"if (it != {idx}.end()) out.insert(out.end(), it->second.begin(), it->second.end()); }} }} "
                f"catch (const drift::dd::store::Skip&) {{}} return drift::dd::store::Values::unique(std::move(out)); }}()")

    def finding(self, domain: str, c: dict, env: dict, indent: str) -> str:
        """Where, the assertion, and the finding when both hold."""
        where = self.x.expr(c["where"], env, domain)[0] if c.get("where") else "true"
        if "assert" in c:
            cond, _ = self.x.expr(c["assert"]["expr"], env, domain)
            broken = f"({cond})" if c["assert"]["mode"] == "never" else f"!({cond})"
        else:  # a check with no assertion reports every binding its where takes (the engine's CheckRunner::reports)
            broken = "true"
        # the values, each evaluated before the finding is made: one that reads an absent drops it (CheckRunner::reports)
        values = c.get("values", {})
        locals_ = "".join(f"{indent}    const std::string val_{Names.ident(name)} = "
                          f"{self.x.text_of(*self.x.expr(e, env, domain), domain)};\n" for name, e in values.items())
        msg = self.x.message(c["message"], env, domain, {name: f"val_{Names.ident(name)}" for name in values})
        # a check with no for reports once, with no subject and no location (CheckRunner::finding, emitFree)
        about = f"{self.subject(c, env, domain)}, " if c["for"] else ""
        report = "report" if c["for"] else "report_free"
        said = f"{json.dumps(c['code'])}, {json.dumps(c['severity'])}, {about}"
        out = self.placed(c, env, domain, said, msg, f"{indent}    ") if "place" in c else f"{indent}    {report}({said}{msg});\n"
        return (f"{indent}try {{\n{indent}  const bool w = {where};\n{indent}  const bool b = {broken};  "
                f"// both, eagerly (IR.md, engine decision 1)\n{indent}  if (w && b) {{\n{locals_}{out}"
                f"{indent}  }}\n{indent}}} catch (const drift::dd::store::Skip&) {{\n{indent}}}")

    def placed(self, c: dict, env: dict, domain: str, said: str, msg: str, indent: str) -> str:
        """place at P (CheckRunner::place): closing(c), where the ref that closes the cycle is written, or an entity's
        line; one unwritten, or an entity that reads an absent, leaves the finding at its subject (DS-1048)."""
        at = c["place"]
        if at.get("call") == "closing":
            cycle = env[at["args"][0]["path"][0]][0]
            return (f"{indent}if ({cycle}.placed) report_placed({said}{cycle}.file, {cycle}.line, {msg});\n"
                    f"{indent}else report({said}{msg});\n")
        code, t = self.x.expr(at, env, domain)
        if t[0] != "entity":
            raise ValueError(f"{c['code']}: place at a {t[0]}, which is no instance")
        entity = f"drift::dd::store::StoreBase::entity({code})" if code in self.x.named else code
        subject = self.subject(c, env, domain)
        return (f"{indent}int placed = {subject};\n{indent}try {{\n{indent}  placed = {entity};\n"
                f"{indent}}} catch (const drift::dd::store::Skip&) {{\n{indent}}}\n"
                f"{indent}report_at({said}placed, {msg});\n")
