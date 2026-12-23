"""The calls an expression makes, as C++ over the generated store."""
from __future__ import annotations

import json

from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.expressions import Expressions
from driftdomain.ir.names import Names
from driftdomain.ir.quantifiers import Quantifiers


class Calls:
    """One member per call the IR names, found by its name; each gives (C++ code, type) as Expressions does."""

    def __init__(self, expressions: Expressions):
        self.x: Expressions = expressions
        self.table = {
            "empty": self.empty, "count": self.count, "matches": self.matches, "changed": self.changed,
            "written": self.written, "intersects": self.intersects, "base": self.base, "revision": self.revision,
            "changed-keys": self.changed_keys, "no-cycle": self.no_cycle, "stem": self.stem,
            "one-edit-apart": self.one_edit_apart, "join": self.join, "folder": self.folder, "resolved": self.resolved,
            "same": self.same, "targets": self.targets, "unknown": self.unknown, "outside": self.outside, "kind": self.kind, "plural": self.plural,
            "first": self.first, "rest": self.rest, "key": self.key, "closure": self.closure,
            "reachable": self.reachable, "split": self.split, "split-outside-quotes": self.split_outside_quotes, "unique": self.unique, "if": self.choice,
            "members": self.members, "member": self.member, "each": self.each, "unqualified": self.unqualified,
        }

    def call(self, e: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """The call's C++ and its type; a call the generator does not translate is refused."""
        fn = e["call"]
        if fn not in self.table and fn in self.x.model.predicates:
            return self.predicate(fn, e["args"], env, domain)
        if fn not in self.table:
            raise ValueError(f"no function {fn}")
        return self.table[fn](e["args"], env, domain)

    def _arg(self, args: list, i: int, env: dict, domain: str) -> str:
        return self.x.expr(args[i], env, domain)[0]

    def _members(self, args: list, env: dict, domain: str, raw: bool = False) -> tuple[str, tuple]:
        """The first argument; a group or a cycle as the list of its names (the engine's value of one). `raw`, as
        Expressions.raw gives it."""
        code, t = (self.x.raw if raw else self.x.expr)(args[0], env, domain)
        return (f"{code}.names", ("list", "list<text>")) if t[0] in ("group", "cycle") else (code, t)

    def empty(self, args: list, env: dict, domain: str):
        return f"{self._members(args, env, domain, raw=True)[0]}.empty()", ("bool",)

    def count(self, args: list, env: dict, domain: str):
        return f"static_cast<int>({self._members(args, env, domain, raw=True)[0]}.size())", ("int",)

    def matches(self, args: list, env: dict, domain: str):
        """matches(x, rx): a text or an enum's value as it is; any other value as its JSON (Calls::matches)."""
        c, t = self.x.expr(args[0], env, domain)
        if t[0] in ("int", "float", "bool"):
            c = f"drift::dd::store::Ojson({c}).dump()"
        rx = self._arg(args, 1, env, domain)
        if "lit" in args[1]:  # the engine takes a literal only: compiled once, not at every match
            rx = f"[]() -> const std::regex& {{ static const std::regex r({rx}); return r; }}()"
        else:
            rx = f"std::regex({rx})"
        return f"std::regex_search({c}, {rx})", ("bool",)

    def changed(self, args: list, env: dict, domain: str):
        idc, _, rest = self.x.walk(args[0]["path"], env)
        return f"changed({self.x.sure(idc)}, {json.dumps(rest[-1])})", ("bool",)

    def written(self, args: list, env: dict, domain: str):
        idc, kind, rest = self.x.walk(args[0]["path"], env)
        if kind == ("json",) and len(rest) == 1:  # a field of a bound record: written when it holds it, not null
            k = json.dumps(rest[0])
            return f"({idc}.is_object() && {idc}.contains({k}) && !{idc}.at({k}).is_null())", ("bool",)
        if not rest:
            raise ValueError("written takes a path to an attribute or a ref")
        return f"at({self.x.sure(idc)}).keys.count({self.x.model.key(rest[-1])} /* {rest[-1]} */) > 0", ("bool",)

    def intersects(self, args: list, env: dict, domain: str):
        a, b = self.x.raw(args[0], env, domain)[0], self.x.raw(args[1], env, domain)[0]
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
        c, t = self._members(args, env, domain)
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
        return f"{name}({self.x.sure(idc)})", ("bool",)

    def _entity(self, args: list, env: dict, domain: str, fn: str) -> str:
        code, t = self.x.expr(args[0], env, domain)
        if t[0] != "entity":
            raise ValueError(f"{fn} takes an entity, not a {t[0]}")
        return self.x.sure(code)

    def folder(self, args: list, env: dict, domain: str):
        """folder(x): the folder holding x's file (Calls::folder); x with no location reads as absent."""
        return f"folder({self._entity(args, env, domain, 'folder')})", ("text",)

    def resolved(self, args: list, env: dict, domain: str):
        """resolved(p): p is an instance (Calls::resolved), so false for an element bound to a name nothing holds,
        or for anything that is no entity."""
        code, t = self.x.expr(args[0], env, domain)
        if t[0] != "entity":
            return f"(static_cast<void>({code}), false)", ("bool",)
        return (f"({code} >= 0)" if code in self.x.named else "true"), ("bool",)

    def same(self, args: list, env: dict, domain: str):
        """same(a, b): two sets of the same instances, or two lists of the same values, each counted once."""
        l, lt = self.x.expr(args[0], env, domain)
        r, rt = self.x.expr(args[1], env, domain)
        if lt[0] != rt[0] or lt[0] not in ("set", "list"):
            raise ValueError(f"same takes two sets or two lists, not a {lt[0]} and a {rt[0]}")
        owner = "drift::dd::store::StoreBase" if lt[0] == "set" else "drift::dd::store::Values"
        return f"{owner}::same({l}, {r})", ("bool",)

    def targets(self, args: list, env: dict, domain: str):
        """targets(x.ref): the names the ref writes on x, as written (Calls::targets)."""
        idc, kind, rest = self.x.walk(args[0]["path"], env)
        if len(rest) != 1 or not isinstance(kind, str) or not self.x.model.ref(kind, rest[0]):
            raise ValueError(f"targets takes a path to a ref: {'.'.join(args[0]['path'])}")
        return f"wrote({self.x.sure(idc)}, {json.dumps(rest[0])})", ("list", "list<text>")

    def unknown(self, args: list, env: dict, domain: str):
        """unknown(x): the attributes, then the refs, x writes and its kind does not declare (Calls::unknown)."""
        return f"at({self._entity(args, env, domain, 'unknown')}).unknown", ("list", "list<text>")

    def outside(self, args: list, env: dict, domain: str):
        """outside(x.a): what x writes to a, an attribute typed an enum or a list or set of one, that the enum does not
        hold, in the order written (Calls::outside, DS-1109)."""
        path = args[0].get("path") if len(args) == 1 and isinstance(args[0], dict) else None
        idc, kind, rest = self.x.walk(path, env) if path else ("", None, [])
        attribute = self.x.model.attribute(kind, rest[0]) if len(rest) == 1 and isinstance(kind, str) else None
        if not attribute or not attribute.closed:
            raise ValueError(f"outside takes an attribute typed an enum or a list or set of one: {'.'.join(path or [])}")
        return f"outside_of({self.x.sure(idc)}, {json.dumps(rest[0])})", ("list", "list<text>")

    def kind(self, args: list, env: dict, domain: str):
        """kind(x): x's kind as the language writes it, without domain or modules (Calls::kind); x of no loaded kind
        reads as absent."""
        idc = self._entity(args, env, domain, "kind")
        names = ", ".join(json.dumps(k.name.rsplit(".", 1)[-1]) for k in self.x.model.order)
        body = (f"std::string Store::kind_name(int id) const {{\n  static const std::vector<std::string> kNames{{{names}}};\n"
                f"  if (at(id).kind < 0) throw drift::dd::store::Skip{{}};\n"
                f"  return kNames[static_cast<std::size_t>(at(id).kind)];\n}}")
        self.x.members.add("kind_name", body, "std::string kind_name(int id) const;")
        return f"kind_name({idc})", ("text",)

    def plural(self, args: list, env: dict, domain: str):
        """plural(n, one, many): one when n is 1, many otherwise (Calls::plural)."""
        n = self._arg(args, 0, env, domain)
        return f"({n} == 1 ? std::string({self._arg(args, 1, env, domain)}) : std::string({self._arg(args, 2, env, domain)}))", ("text",)

    def _list(self, args: list, env: dict, domain: str, fn: str) -> tuple[str, tuple]:
        code, t = self._members(args, env, domain)
        if t[0] != "list":
            raise ValueError(f"{fn} takes a list, not a {t[0]}")
        return code, t

    def split(self, args: list, env: dict, domain: str):
        """split(x, sep): a text (or a name) cut at sep, each part trimmed, the empty ones dropped (Calls::split)."""
        sep, _ = self.x.expr(args[1], env, domain)
        return (f"drift::dd::store::Values::split({self._name_text('split', args[:1], env, domain)}, {sep})",
                ("list", "list<text>"))

    def split_outside_quotes(self, args: list, env: dict, domain: str):
        """split-outside-quotes(x, sep): as split, a sep between double quotes not cutting (Calls::split, DS-1088)."""
        sep, _ = self.x.expr(args[1], env, domain)
        text = self._name_text("split-outside-quotes", args[:1], env, domain)
        return f"drift::dd::store::Values::splitOutsideQuotes({text}, {sep})", ("list", "list<text>")

    def unique(self, args: list, env: dict, domain: str):
        """unique(list): each value once, sorted (Calls::unique)."""
        code, t = self._list(args, env, domain, "unique")
        return f"drift::dd::store::Values::unique({code})", t

    def choice(self, args: list, env: dict, domain: str):
        """if(c, a, b): a when c holds, else b; only the side chosen is evaluated (Calls::choice)."""
        c, ct = self.x.expr(args[0], env, domain)
        if ct != ("bool",):
            raise ValueError("if takes a condition first")
        a, at = self.x.expr(args[1], env, domain)
        b, bt = self.x.expr(args[2], env, domain)
        if at != bt:
            raise ValueError(f"if gives a {at[0]} on one side and a {bt[0]} on the other")
        return f"(({c}) ? {a} : {b})", at

    def members(self, args: list, env: dict, domain: str):
        """members(e): the enum's values in their order, as a list of texts made once (CheckLoader: a literal)."""
        path = args[0].get("path", []) if len(args) == 1 and isinstance(args[0], dict) else []
        e = self.x.model.enums.get((domain, path[0])) if len(path) == 1 else None
        if not e:
            raise ValueError(f"members takes the name of an enum of {domain}")
        values, _ = self.x.literal(list(e.values))
        return f"[]() -> const std::vector<std::string>& {{ static const std::vector<std::string> v = {values}; return v; }}()", (
            "list", "list<text>")

    def first(self, args: list, env: dict, domain: str):
        """first(list): its first value, absent when it is empty (Calls::firstOrRest); a group's first member."""
        code, t = self.x.expr(args[0], env, domain)
        if t[0] == "group":
            return f"drift::dd::store::Values::first({code}.ids)", ("entity", t[1])
        code, t = self._list(args, env, domain, "first")
        return f"drift::dd::store::Values::first({code})", self.x.quantifiers.element(t[1])

    def rest(self, args: list, env: dict, domain: str):
        """rest(list): every value but the first, absent when it is empty; a group's members but the first."""
        code, t = self.x.expr(args[0], env, domain)
        if t[0] == "group":
            return f"drift::dd::store::Values::rest({code}.ids)", ("set", t[1])
        code, t = self._list(args, env, domain, "rest")
        return f"drift::dd::store::Values::rest({code})", t

    def key(self, args: list, env: dict, domain: str):
        """key(a, b, ...): one text of its arguments, an instance by its qualified name, each ended by a unit
        separator (Calls::key), so two keys are equal when every argument is."""
        parts = []
        for a in args:
            code, t = self.x.expr(a, env, domain)
            parts.append(f"at({self.x.sure(code)}).qname()" if t[0] == "entity" else self.x.text_of(code, t, domain))
        return "(" + " + ".join(f'{p} + "\\x1f"' for p in parts) + ")", ("text",)

    def closure(self, args: list, env: dict, domain: str):
        """closure(x.ref): everything the ref (or an inverse) reaches from x at any depth, x itself only on a cycle,
        sorted (Calls::closure): a member function walking the ref's relation once per instance reached."""
        idc, kind, rest = self.x.walk(args[0]["path"], env)
        if len(rest) != 1 or not isinstance(kind, str):
            raise ValueError(f"closure takes a path from an instance to a ref: {'.'.join(args[0]['path'])}")
        step, t = self.x.step("n", kind, rest[0])
        if t[0] != "set":
            raise ValueError(f"closure walks a ref, and {kind}'s {rest[0]} is a {t[0]}")
        name = f"closure_{Names.ident(kind)}_{Names.ident(rest[0])}"
        first = self.x.step("from", kind, rest[0])[0]
        body = (f"std::vector<int> Store::{name}(int from) const {{\n  std::set<int> seen;\n"
                f"  const auto& start = {first};\n  std::vector<int> todo(start.begin(), start.end());\n"
                f"  while (!todo.empty()) {{\n    const int n = todo.back();\n    todo.pop_back();\n"
                f"    if (!seen.insert(n).second) continue;\n    for (int m : {step}) todo.push_back(m);\n  }}\n"
                f"  return std::vector<int>(seen.begin(), seen.end());\n}}")
        self.x.members.add(name, body, f"std::vector<int> {name}(int from) const;")
        return f"{name}({self.x.sure(idc)})", t

    def member(self, args: list, env: dict, domain: str):
        """member(x.R, name): x's member of that name, the nearest along R (x first) that holds one whose own name it
        is, else the nearest that holds overloads of it, name(...), only when there is one (Calls::member, ds's
        Resolver::member, DS-958): a member function per kind and ref, over the kind's refs whose base is contains."""
        idc, kind, rest = self.x.walk(args[0]["path"], env)
        if len(rest) != 1 or not isinstance(kind, str):
            raise ValueError(f"member takes x.R, an instance and the ref to climb: {'.'.join(args[0]['path'])}")
        climb = self.x.model.ref(kind, rest[0])
        if climb is None or climb.target != kind:
            raise ValueError(f"member climbs a ref from {kind} back to {kind}, and {rest[0]} is not one")
        held = [r for r in self.x.model.refs(self.x.model.kinds[kind]) if r.base == "contains"]
        if not held:
            raise ValueError(f"member reads what {kind} holds, and it holds nothing")
        wanted, wt = self.x.expr(args[1], env, domain)
        if wt[0] == "entity":  # an instance's own name: its name's last dotted part, before any '('
            wanted = (f"[&](const std::string& n_) {{ const std::string b_ = n_.substr(0, n_.find('(')); "
                      f"return b_.substr(b_.rfind('.') == std::string::npos ? 0 : b_.rfind('.') + 1); }}(at({self.x.sure(wanted)}).name)")
        elif wt[0] != "text":
            raise ValueError("member takes a name, a text or an instance")
        name = f"member_{Names.ident(kind)}_{Names.ident(rest[0])}"
        gather = "".join(f"    for (int m : {r.table}.targets(t)) held.push_back(m);\n" for r in held)
        body = (f"std::vector<int> Store::{name}(int from, const std::string& wanted) const {{\n"
                f"  const auto own = [this](int m, bool* overload) {{\n"
                f"    const std::string& n = at(m).name;\n    const std::size_t open = n.find('(');\n"
                f"    *overload = open != std::string::npos && n.back() == ')';\n"
                f"    const std::string bare = n.substr(0, open);\n    const std::size_t dot = bare.rfind('.');\n"
                f"    return bare.substr(dot == std::string::npos ? 0 : dot + 1);\n  }};\n"
                f"  const auto members = [this](int t) {{\n    std::vector<int> held;\n{gather}"
                f"    std::sort(held.begin(), held.end());\n    held.erase(std::unique(held.begin(), held.end()), held.end());\n"
                f"    return held;\n  }};\n"
                f"  for (const bool overloads : {{false, true}}) {{\n"
                f"    std::vector<int> level{{from}};\n    std::set<int> seen;\n"
                f"    while (!level.empty()) {{\n      std::vector<int> next, found;\n"
                f"      for (const int t : level) {{\n        if (!seen.insert(t).second) continue;\n"
                f"        for (const int m : members(t)) {{\n          bool overload = false;\n"
                f"          if (own(m, &overload) == wanted && overload == overloads) found.push_back(m);\n        }}\n"
                f"        if (!overloads && !found.empty()) return {{found.front()}};\n"
                f"        const auto& bases = {climb.table}.inOrder(t);  // as written: ds climbs bases so\n"
                f"        next.insert(next.end(), bases.begin(), bases.end());\n      }}\n"
                f"      if (overloads && !found.empty()) return found.size() == 1 ? found : std::vector<int>{{}};\n"
                f"      level.swap(next);\n    }}\n  }}\n  return {{}};\n}}")
        self.x.members.add(name, body, f"std::vector<int> {name}(int from, const std::string& wanted) const;")
        targets = "|".join(dict.fromkeys(r.target for r in held))
        return f"{name}({self.x.sure(idc)}, {wanted})", ("set", targets)

    def each(self, args: list, env: dict, domain: str):
        """each(records, key): the key of each record as text, "" where a record writes none (Calls::each, DS-958)."""
        code, t = self._list(args, env, domain, "each")
        key, kt = self.x.expr(args[1], env, domain)
        if kt[0] != "text":
            raise ValueError("each takes a key, a text")
        return f"drift::dd::store::Values::each({code}, {key})", ("list", "list<text>")

    def unqualified(self, args: list, env: dict, domain: str):
        """unqualified(x): a type's text without its qualifiers and spaces, or each member's of a list of texts
        (Calls::unqualified, ds's WrittenType, DS-958)."""
        code, t = self.x.expr(args[0], env, domain)
        if t[0] == "list":
            return f"drift::dd::store::Values::unqualified({code})", ("list", "list<text>")
        if t[0] not in ("text", "entity"):
            raise ValueError(f"unqualified takes a text or a list of texts, not a {t[0]}")
        return f"drift::dd::store::Values::unqualified({f'at({code}).name' if t[0] == 'entity' else code})", ("text",)

    def predicate(self, name: str, args: list, env: dict, domain: str) -> tuple[str, tuple]:
        """A domain's predicate, called with instances: a member function of its own (predicate_member) evaluating
        its expression over them (Calls::predicate)."""
        where, decl = self.x.model.predicates[name]
        params = [(f"p_{Names.ident(p['var'])}", p["var"], self.x.model.qualify(where, p["entity"])) for p in decl["params"]]
        if len(args) != len(params):
            raise ValueError(f"{name} takes {len(params)} instances, called with {len(args)}")
        member = self.predicate_member(name, where, decl["expr"], params)
        codes = []
        for a in args:
            code, t = self.x.expr(a, env, domain)
            if t[0] != "entity":
                raise ValueError(f"{name} takes instances, and is called with a {t[0]}")
            codes.append(self.x.sure(code))
        return f"{member}({', '.join(codes)})", ("bool",)

    def predicate_member(self, name: str, where: str, expr: dict, params: list) -> str:
        """pred_<name>: declared before its expression is translated, so a recursive call finds it. A call back into
        one being evaluated with the same instances is false, so a recursive predicate ends; an absent value inside
        it is absent to the caller."""
        member = f"pred_{Names.ident(name)}"
        signature = f"{member}({', '.join(f'int {c}' for c, _, _ in params)})"
        if f"bool {signature};" in self.x.members.decls:
            return member
        self.x.members.add(member, "", f"bool {signature};")
        inner = {var: (c, kind) for c, var, kind in params}
        inner[""] = inner[params[0][1]]
        body, _ = self.x.expr(expr, inner, where)
        self.x.members.helpers[self.x.members.decls.index(f"bool {signature};")] = (
            f"bool Store::{signature} {{\n"
            f"  static std::set<std::vector<int>> busy;  // the calls being evaluated: one back into them is false\n"
            f"  const std::vector<int> key{{{', '.join(c for c, _, _ in params)}}};\n  if (!busy.insert(key).second) return false;\n"
            f"  try {{\n    const bool out = {body};\n    busy.erase(key);\n    return out;\n"
            f"  }} catch (...) {{\n    busy.erase(key);\n    throw;\n  }}\n}}")
        return member

    def reachable(self, args: list, env: dict, domain: str):
        """reachable(start, records, "from", "to"): the names reached from start through the records' from -> to
        edges, sorted (Calls::reachable); start is an instance's name or a text."""
        start, st = self.x.expr(args[0], env, domain)
        name = self.x._name(start) if st[0] == "entity" else start
        records, rt = self.x.expr(args[1], env, domain)
        if rt[0] != "list" or not CppTypes.records(Quantifiers.element_name(rt[1])):
            raise ValueError(f"reachable walks a list of records, not a {rt[1] if rt[0] == 'list' else rt[0]}")
        ends = ", ".join(self._arg(args, k, env, domain) for k in (2, 3))
        return f"drift::dd::store::Values::reachable({name}, {records}, {ends})", ("list", "list<text>")
