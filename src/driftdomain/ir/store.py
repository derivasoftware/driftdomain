"""The store of a loaded set of domains, as generated C++: a typed table per entity, the instances interned to ints
in load order, a relation table per ref indexed both ways, the core's free checks, every rule and every check of the
domains compiled to typed C++ from the IR's expression trees, and the findings document."""
from __future__ import annotations

import json

from driftdomain.ir.headers import value_type
from driftdomain.ir.model import Attribute, Enum, Kind, Model, Ref, ident, pascal


def s(text: str) -> str:
    """A C++ string literal."""
    return "std::string(" + json.dumps(text, ensure_ascii=False) + ")"


class Store:
    def __init__(self, model: Model):
        self.m = model
        self.parsers: dict[str, tuple[str, str]] = {}  # type key -> (function name, C++ code)
        self.helpers: list[str] = []  # generated member functions (bodies)
        self.decls: list[str] = []  # their declarations
        self.n = 0

    # ---- names ---------------------------------------------------------------------------------------------------
    def table(self, k: Kind) -> str:
        return "t_" + k.id[2:]

    def kind_index(self, k: Kind) -> int:
        return self.m.order.index(k)

    def fresh(self, stem: str) -> str:
        self.n += 1
        return f"{stem}_{self.n}"

    # ---- parsing a written value into its C++ type ------------------------------------------------------------------
    def parser(self, a: Attribute) -> str:
        key = f"enum:{a.enum.domain}:{a.enum.name}" if a.enum else str(a.type)
        if key in self.parsers:
            return self.parsers[key][0]
        name = f"parse_{len(self.parsers)}"
        vt = value_type(a)
        if a.enum:
            branches = "\n".join(f'  if (s == {json.dumps(v)}) {{ out = {a.enum.cpp}::{ident(v)}; return true; }}' for v in a.enum.values)
            body = f"  if (!j.is_string()) return false;\n  const std::string s = j.get<std::string>();\n{branches}\n  return false;"
        else:
            body = self._parse_body(str(a.type))
        self.parsers[key] = (name, f"static bool {name}(const dd::ojson& j, {vt}& out) {{\n{body}\n}}")
        return name

    def _parse_body(self, t: str) -> str:
        t = t.strip()
        if t in ("text", "date", "duration"):
            return "  if (!j.is_string()) return false;\n  out = j.get<std::string>();\n  return true;"
        if t == "int":
            return "  if (!j.is_number_integer()) return false;\n  out = j.get<std::int64_t>();\n  return true;"
        if t == "float" or t.startswith("quantity<"):
            return "  if (!j.is_number()) return false;\n  out = j.get<double>();\n  return true;"
        if t == "bool":
            return "  if (!j.is_boolean()) return false;\n  out = j.get<bool>();\n  return true;"
        for outer, add in (("list<", "out.push_back(v)"), ("set<", "out.insert(v)")):
            if t.startswith(outer):
                inner = t[len(outer):-1]
                sub = self.parser(Attribute("_", inner, False, None, False, None, ""))
                from driftdomain.ir.headers import element_type
                return (f"  if (!j.is_array()) return false;\n  out = {{}};\n  for (const auto& e : j) {{\n"
                        f"    {element_type(inner)} v;\n    if (!{sub}(e, v)) return false;\n    {add};\n  }}\n  return true;")
        if t.startswith("map<"):
            from driftdomain.ir.headers import element_type
            _, v = t[4:-1].split(",", 1)
            sub = self.parser(Attribute("_", v.strip(), False, None, False, None, ""))
            return (f"  if (!j.is_object()) return false;\n  out = {{}};\n  for (const auto& [k, e] : j.items()) {{\n"
                    f"    {element_type(v)} v;\n    if (!{sub}(e, v)) return false;\n    out[k] = v;\n  }}\n  return true;")
        raise ValueError(f"no parser for {t}")

    # ---- typed access ----------------------------------------------------------------------------------------------
    def accessor(self, k: Kind) -> str:
        """as_<k>(id): the instance as its kind's struct (a descendant seen through its base)."""
        name = f"as_{k.id[2:]}"
        cases = "\n".join(f"    case {self.kind_index(c)}: return &{self.table(c)}[at(id).index];" for c in self.m.concrete(k.qname))
        return name, (f"const {k.cpp}* Store::{name}(int id) const {{\n  switch (at(id).kind) {{\n{cases}\n"
                      f"    default: return nullptr;\n  }}\n}}"), f"const {k.cpp}* {name}(int id) const;"

    def getter(self, k: Kind, a: Attribute) -> str:
        """get_<k>_<a>(id): the attribute's value, or Skip when it has none."""
        name = f"get_{k.id[2:]}_{ident(a.name)}"
        acc = f"as_{k.id[2:]}"
        unwrap = "*o->" if (a.optional and not a.has_default) else "o->"
        # by const reference: the value lives in its kind's table, which nothing changes while the checks run
        body = (f"const {value_type(a)}& Store::{name}(int id) const {{\n  if (!at(id).present.count({json.dumps(a.name)})) throw dd::Skip{{}};\n"
                f"  const auto* o = {acc}(id);\n  return {unwrap}{ident(a.name)};\n}}")
        return name, body, f"const {value_type(a)}& {name}(int id) const;"

    # ---- expressions -----------------------------------------------------------------------------------------------
    def expr(self, e: dict, env: dict[str, tuple[str, str]], domain: str) -> tuple[str, tuple]:
        """C++ code for an expression and its type. env maps a variable to (C++ id expression, qualified kind); the
        rule's own instance is the variable '' ."""
        if "lit" in e:
            v = e["lit"]
            if isinstance(v, bool):
                return ("true" if v else "false"), ("bool",)
            if isinstance(v, int):
                return str(v), ("int",)
            if isinstance(v, float):
                return repr(v), ("float",)
            if isinstance(v, list):
                return "std::vector<std::string>{" + ", ".join(s(x) for x in v) + "}", ("list", "list<text>")
            return s(v), ("text",)
        if "enum" in e:
            return e["enum"], ("enumlit",)
        if "path" in e:
            return self.path(e["path"], env)
        if "call" in e:
            return self.call(e, env, domain)
        op = e["op"]
        if op == "not":
            c, _ = self.expr(e["e"], env, domain)
            return f"(!({c}))", ("bool",)
        if op in ("and", "or", "implies"):
            l, _ = self.expr(e["l"], env, domain)
            r, _ = self.expr(e["r"], env, domain)
            # eager, as the engine (IR.md, engine decision 1): both sides are evaluated, so an absent read on
            # either skips the binding even when the other side would already decide
            combine = {"and": "l && r", "or": "l || r", "implies": "!l || r"}[op]
            return f"([&] {{ const bool l = {l}; const bool r = {r}; return {combine}; }}())", ("bool",)
        return self.compare(op, e["l"], e["r"], env, domain)

    def compare(self, op, le, re_, env, domain):
        l, lt = self.expr(le, env, domain)
        r, rt = self.expr(re_, env, domain)
        if lt[0] == "enumlit" and rt[0] == "enum":
            l, lt, r, rt = r, rt, l, lt
            op = {"<": ">", ">": "<", "<=": ">=", ">=": "<="}.get(op, op)
        if rt[0] == "enumlit":
            if lt[0] != "enum":
                raise ValueError("an enum value compared with something that is no enum")
            r = f"{lt[1].cpp}::{ident(r)}"
        if lt[0] == "entity" and rt[0] == "set":
            l, lt, r, rt = r, rt, l, lt
        if lt[0] == "set" and rt[0] == "entity":
            if op not in ("==", "!="):
                raise ValueError("a set is only compared by == or !=")
            c = f"dd::StoreBase::contains({l}, {r})"
            return (c if op == "==" else f"(!{c})"), ("bool",)
        if lt[0] == "set" and rt[0] == "set":
            c = f"dd::StoreBase::same({l}, {r})"
            return (c if op == "==" else f"(!{c})"), ("bool",)
        return f"({l} {op} {r})", ("bool",)

    def walk(self, path: list[str], env):
        """(id code, kind) of the entity the path starts from, and the steps left."""
        if path and path[0] in env and path[0] != "":
            idc, kind = env[path[0]]
            return idc, kind, path[1:]
        idc, kind = env[""]
        return idc, kind, path

    def path(self, path: list[str], env):
        idc, kind, rest = self.walk(path, env)
        if not rest:
            return idc, ("entity", kind)
        if len(rest) > 1:
            raise ValueError(f"a path goes one step from an entity: {'.'.join(path)}")
        step = rest[0]
        if step == "name":
            return f"at({idc}).name", ("text",)
        a = self.m.attribute(kind, step)
        if a:
            owner = self.m.kinds[kind]
            name, body, decl = self.getter(owner, a)
            self._add(name, body, decl)
            t = ("enum", a.enum) if a.enum else ("list", str(a.type)) if str(a.type).startswith(("list<", "set<", "map<")) else (
                {"text": "text", "date": "text", "duration": "text", "int": "int", "float": "float", "bool": "bool"}.get(str(a.type), "float"),)
            return f"{name}({idc})", t
        r = self.m.ref(kind, step)
        if r:
            return f"{r.table}.targets({idc})", ("set", r.target)
        inv = self.m.inverse(kind, step)
        if inv:
            return f"{inv.table}.sources({idc})", ("set", inv.owner)
        raise ValueError(f"{kind} has no attribute or ref {step}")

    def call(self, e, env, domain):
        fn, args = e["call"], e["args"]
        if fn in ("empty", "count"):
            c, t = self.expr(args[0], env, domain)
            return (f"{c}.empty()", ("bool",)) if fn == "empty" else (f"static_cast<int>({c}.size())", ("int",))
        if fn == "matches":
            c, _ = self.expr(args[0], env, domain)
            rx, _ = self.expr(args[1], env, domain)
            return f"std::regex_search({c}, std::regex({rx}))", ("bool",)
        if fn == "changed":
            idc, _, rest = self.walk(args[0]["path"], env)
            return f"changed({idc}, {json.dumps(rest[-1])})", ("bool",)
        if fn == "written":
            idc, _, rest = self.walk(args[0]["path"], env)
            if not rest:
                raise ValueError("written takes a path to an attribute or a ref")
            return f"at({idc}).keys.count({json.dumps(rest[-1])}) > 0", ("bool",)
        if fn == "intersects":
            a, _ = self.expr(args[0], env, domain)
            b, _ = self.expr(args[1], env, domain)
            return f"dd::intersects({a}, {b})", ("bool",)
        if fn in ("base", "revision"):
            c, t = self.expr(args[0], env, domain)
            text = f"at({c}).name" if t[0] == "entity" else c
            if t[0] not in ("entity", "text"):
                raise ValueError(f"{fn} takes a text or an entity")
            return (f"dd::base_of({text})", ("text",)) if fn == "base" else (f"dd::revision_of({text})", ("int",))
        if fn == "changed-keys":
            a, _ = self.expr(args[0], env, domain)
            b, _ = self.expr(args[1], env, domain)
            ex = self.expr(args[2], env, domain)[0] if len(args) > 2 else "std::vector<std::string>{}"
            return f"dd::changed_keys({a}, {b}, {ex})", ("list", "list<text>")
        if fn == "no-cycle":
            idc, kind, rest = self.walk(args[0]["path"], env)
            r = self.m.ref(kind, rest[-1])
            name = f"no_cycle_{r.table}"
            body = (f"bool Store::{name}(int start) const {{\n  std::vector<int> todo = {r.table}.targets(start);\n"
                    f"  std::set<int> seen;\n  while (!todo.empty()) {{\n    const int x = todo.back();\n    todo.pop_back();\n"
                    f"    if (x == start) return false;\n    if (!seen.insert(x).second) continue;\n"
                    f"    for (int y : {r.table}.targets(x)) todo.push_back(y);\n  }}\n  return true;\n}}")
            self._add(name, body, f"bool {name}(int start) const;")
            return f"{name}({idc})", ("bool",)
        raise ValueError(f"no function {fn}")

    def _add(self, name, body, decl):
        if decl not in self.decls:
            self.decls.append(decl)
            self.helpers.append(body)

    # ---- message templates -------------------------------------------------------------------------------------------
    def text_of(self, code: str, t: tuple, domain: str) -> str:
        """C++ for the text a message writes of a value."""
        kind = t[0]
        if kind == "enum":
            names = "{" + ", ".join(json.dumps(v) for v in t[1].values) + "}"
            return f"std::vector<std::string>{names}[static_cast<std::size_t>({code})]"
        if kind == "int":
            return f"std::to_string({code})"
        if kind == "float":
            return f"dd::StoreBase::number({code})"
        if kind == "bool":
            return f"std::string(({code}) ? \"true\" : \"false\")"
        if kind == "entity":
            return f"shown({code}, {json.dumps(domain)})"
        if kind == "set":
            return f"shown({code}, {json.dumps(domain)})"
        if kind == "text":
            return code
        if kind == "list":
            return f"dd::joined({code})"
        raise ValueError(f"a message cannot write a {kind}")

    def message(self, template: str, env, domain: str, extra: dict[str, str]) -> str:
        """A lambda filling the template's keys at run time."""
        keys = []
        i = 0
        while (i := template.find("{", i)) >= 0:
            j = template.find("}", i)
            keys.append(template[i + 1:j])
            i = j + 1
        branches = []
        for key in dict.fromkeys(keys):
            if key in extra:
                val = extra[key]
            elif key == "name":
                val = f"shown({env[''][0]}, {json.dumps(domain)})"
            else:
                parts = key.split(".")
                code, t = self.path(parts if parts[0] in env else parts, env)
                val = self.text_of(code, t, domain)
            branches.append(f"if (k == {json.dumps(key)}) {{ try {{ return {val}; }} catch (const dd::Skip&) {{ return std::string(); }} }}")
        body = " ".join(branches)
        return f"dd::fill({s(template)}, [&](const std::string& k) -> std::string {{ {body} return \"{{\" + k + \"}}\"; }})"

    # ---- the pieces of Store ---------------------------------------------------------------------------------------
    def loader(self, k: Kind) -> str:
        lines = [f"void Store::load_{k.id[2:]}(int id, const dd::ojson& j) {{",
                 f"  {k.cpp}& o = {self.table(k)}.back();", "  Instance& in = instances[static_cast<std::size_t>(id)];",
                 "  o.name = in.name;", '  const dd::ojson attrs = j.contains("attributes") ? j["attributes"] : dd::ojson::object();',
                 '  const dd::ojson refs = j.contains("refs") ? j["refs"] : dd::ojson::object();']
        attrs = self.m.attributes(k)
        refs = self.m.refs(k)
        for a in attrs:
            p = self.parser(a)
            key = json.dumps(a.name)
            target = f"o.{ident(a.name)}"
            assign = (f"{{ {value_type(a)} v; if ({p}(attrs[{key}], v)) {{ {target} = v; in.present.insert({key}); }} else "
                      f"report(\"E-ATTR-TYPE\", \"error\", id, in.name + \".\" + {s(a.name)} + \" is not a \" + {s(a.type_text)}); }}")
            lines.append(f"  if (attrs.contains({key}) && !attrs[{key}].is_null()) {assign}")
            if a.has_default:
                lines.append(f"  else in.present.insert({key});")
            elif not a.optional:
                lines.append(f"  else report(\"E-ATTR-MISSING\", \"error\", id, in.name + \" lacks \" + {s(a.name)});")
        lines.append("  for (const auto& [key, v] : attrs.items()) in.keys.insert(key);")
        lines.append("  for (const auto& [key, v] : refs.items()) if (v.is_array() && !v.empty()) in.keys.insert(key);")
        known = ", ".join(json.dumps(a.name) for a in attrs)
        lines.append(f"  static const std::set<std::string> kAttrs{{{known}}};")
        lines.append(f"  for (const auto& [key, v] : attrs.items()) if (!kAttrs.count(key)) report(\"E-ATTR-UNKNOWN\", \"error\", id, "
                     f"in.name + \" writes \" + key + \", which \" + {s(k.qname)} + \" does not declare\");")
        known_refs = ", ".join(json.dumps(r.name) for r in refs)
        lines.append(f"  static const std::set<std::string> kRefs{{{known_refs}}};")
        lines.append(f"  for (const auto& [key, v] : refs.items()) if (!kRefs.count(key)) report(\"E-ATTR-UNKNOWN\", \"error\", id, "
                     f"in.name + \" writes \" + key + \", which \" + {s(k.qname)} + \" does not declare\");")
        for r in refs:
            key = json.dumps(r.name)
            into = f"in.written[{key}]"
            lines.append(f"  if (refs.contains({key}) && refs[{key}].is_array()) for (const auto& t : refs[{key}]) if (t.is_string()) "
                         f"{into}.push_back(t.get<std::string>());")
        pat = self.m.pattern(k)
        if pat:
            lines.append(f"  static const std::regex kPattern({s(pat)});")
            lines.append(f"  if (!std::regex_search(in.name, kPattern)) report(\"E-NAME-PATTERN\", \"error\", id, in.name + \" does not match \" + {s(pat)});")
        lines.append("}")
        return "\n".join(lines)

    def resolver(self, k: Kind) -> str:
        """The refs of one instance of k resolved into their relation tables, with their free checks."""
        lines = [f"void Store::resolve_{k.id[2:]}(int id) {{", f"  const {k.cpp}& o = {self.table(k)}[at(id).index];",
                 "  const std::string& n = at(id).name;", "  (void)o;", "  (void)n;"]
        for r in self.m.refs(k):
            tdom = r.target.split("|")[0].split(":")[0]
            written = f"instances[static_cast<std::size_t>(id)].written[{json.dumps(r.name)}]"
            mx = "*" if r.max is None else str(r.max)
            over = "" if r.max is None else f" || {written}.size() > {r.max}"
            under = f"{written}.size() < {r.min}" if r.min > 0 else "false"
            lines.append(f"  if ({under}{over}) report(\"E-MULTIPLICITY\", \"error\", id, n + \".\" + {s(r.name)} + "
                         f"\" has \" + std::to_string({written}.size()) + \" targets, outside [{r.min}..{mx}]\");")
            ok = " || ".join(f"at(to).kind == {self.kind_index(c)}" for c in self.m.concrete(r.target)) or "false"
            lines.append(f"  for (const auto& t : {written}) {{\n"
                         f"    const std::string q = t.find(':') == std::string::npos ? std::string({json.dumps(tdom + ':')}) + t : t;\n"
                         f"    auto it = byName.find(q);\n"
                         f"    if (it == byName.end()) {{ report(\"N-REF-OPEN\", \"note\", id, n + \".\" + {s(r.name)} + \" names \" + t + \", which nothing loaded declares\"); continue; }}\n"
                         f"    const int to = it->second;\n"
                         f"    if (!({ok})) {{ report(\"E-REF-KIND\", \"error\", id, n + \".\" + {s(r.name)} + \" names \" + t + \", which is no \" + {s(r.target)}); continue; }}\n"
                         f"    {r.table}.add(id, to);\n  }}")
        for attr, edges in self.m.transitions(k):
            allowed = ", ".join(f"{{{json.dumps(a)}, {json.dumps(b)}}}" for a, b in sorted(edges))
            lines.append(f"  {{\n    static const std::set<std::pair<std::string, std::string>> kEdges{{{allowed}}};\n"
                         f"    const auto& h = at(id).history;\n"
                         f"    for (std::size_t i = 1; i < h.size(); ++i) {{\n"
                         f"      if (!h[i - 1].contains({json.dumps(attr)}) || !h[i].contains({json.dumps(attr)})) continue;\n"
                         f"      const auto& a = h[i - 1][{json.dumps(attr)}]; const auto& b = h[i][{json.dumps(attr)}];\n"
                         f"      if (!a.is_string() || !b.is_string() || a == b) continue;\n"
                         f"      if (!kEdges.count({{a.get<std::string>(), b.get<std::string>()}})) report(\"E-TRANSITION\", \"error\", id, n + \".\" + "
                         f"{s(attr)} + \" goes from \" + a.get<std::string>() + \" to \" + b.get<std::string>() + \", which its transitions do not allow\");\n"
                         f"    }}\n  }}")
        lines.append("  instances[static_cast<std::size_t>(id)].written.clear();  // resolved: the relation tables hold them now")
        lines.append("}")
        return "\n".join(lines)

    def rules_of(self, k: Kind) -> str:
        lines = [f"void Store::rules_{k.id[2:]}(int id) {{", "  (void)id;"]
        env = {"": ("id", k.qname)}
        for r in self.m.rules(k):
            cond, _ = self.expr(r.expr, env, r.domain)
            msg = self.message(r.message or "{name} breaks {rule}", env, r.domain, {"rule": s(r.label)})
            lines.append(f"  try {{\n    if (!({cond})) report({json.dumps(r.code)}, {json.dumps(r.severity)}, id, {msg});\n  }} catch (const dd::Skip&) {{\n  }}")
        lines.append("}")
        return "\n".join(lines)

    @staticmethod
    def conjuncts(e: dict | None) -> list[dict]:
        if not e:
            return []
        if e.get("op") == "and":
            return Store.conjuncts(e["l"]) + Store.conjuncts(e["r"])
        return [e]

    def walk_by_index(self, var: str, where: dict | None, env) -> str | None:
        """C++ for the ids `var` ranges over when a conjunct of `where` ties it to a variable already bound through a
        ref: `x.ref == var` gives the ref's targets of x (its forward index), `var.ref == x` the ref's sources of x (its
        backward index). None when no conjunct does: then var ranges over every instance."""
        for e in self.conjuncts(where):
            if e.get("op") != "==" or "path" not in e.get("l", {}) or "path" not in e.get("r", {}):
                continue
            for a, b in ((e["l"]["path"], e["r"]["path"]), (e["r"]["path"], e["l"]["path"])):
                if len(a) == 2 and b == [var] and a[0] in env and a[0] != "":
                    idc, kind = env[a[0]]
                    r = self.m.ref(kind, a[1])
                    if r:
                        return f"{r.table}.targets({idc})"
                    inv = self.m.inverse(kind, a[1])
                    if inv:
                        return f"{inv.table}.sources({idc})"
                if len(a) == 1 and len(b) == 2 and b[0] == var and a[0] in env and a[0] != "":
                    idc, _ = env[a[0]]
                    return None if not b[1] else self._sources_of(var, b[1], idc)
        return None

    def _sources_of(self, var: str, step: str, idc: str) -> str | None:
        kind = self._pending.get(var)
        r = self.m.ref(kind, step) if kind else None
        if r:
            return f"{r.table}.sources({idc})"
        inv = self.m.inverse(kind, step) if kind else None
        return f"{inv.table}.targets({idc})" if inv else None

    @staticmethod
    def vars_of(e, names: set[str]) -> set[str]:
        """The check variables an expression reads."""
        if isinstance(e, dict):
            if "path" in e:
                return {e["path"][0]} & names
            out = set()
            for v in e.values():
                out |= Store.vars_of(v, names)
            return out
        if isinstance(e, list):
            out = set()
            for v in e:
                out |= Store.vars_of(v, names)
            return out
        return set()

    def hash_join(self, var: str, c: dict, bound: list[str], names: set[str]):
        """(key expression of var, key expression of the bound variables) when an equality ties them: in `where`, or
        in a `never` assertion (a binding where it fails gives no finding either way). None otherwise."""
        exprs = self.conjuncts(c.get("where"))
        if c["assert"]["mode"] == "never":
            exprs += self.conjuncts(c["assert"]["expr"])
        for e in exprs:
            if e.get("op") != "==":
                continue
            for mine, other in ((e["l"], e["r"]), (e["r"], e["l"])):
                if self.vars_of(mine, names) == {var} and self.vars_of(other, names) and self.vars_of(other, names) <= set(bound):
                    return mine, other
        return None

    def check(self, domain: str, c: dict, index: int) -> str:
        env, loops, closes = {}, [], []
        indent = "  "
        names = {b["var"] for b in c["for"]}
        prelude = []
        self._pending = {b["var"]: self.m.qualify(domain, b["entity"]) for b in c["for"]}
        for b in c["for"]:
            kind = self.m.qualify(domain, b["entity"])
            var = f"v_{ident(b['var'])}"
            ok = " || ".join(f"at({var}).kind == {self.kind_index(x)}" for x in self.m.concrete(kind)) or "false"
            walk = self.walk_by_index(b["var"], c.get("where"), env) if env else None
            join = None if (walk or not env) else self.hash_join(b["var"], c, [x for x in env if x], names)
            if join:
                # an equality on a computed key: index this variable's instances by its key once, look the bound side up
                mine, other = join
                kenv = {b["var"]: (var, kind), "": (var, kind)}
                kcode, ktype = self.expr(mine, kenv, domain)
                ocode, _ = self.expr(other, env, domain)
                ctype = {"text": "std::string", "int": "std::int64_t", "bool": "bool", "float": "double"}.get(ktype[0])
                if ktype[0] == "enum":
                    ctype = ktype[1].cpp
                if ctype:
                    idx = f"idx_{index}_{ident(b['var'])}"
                    prelude.append(f"  std::map<{ctype}, std::vector<int>> {idx};\n"
                                   f"  for (int {var} = 0; {var} < static_cast<int>(instances.size()); ++{var}) {{\n"
                                   f"    if (!({ok})) continue;\n    try {{ {idx}[{kcode}].push_back({var}); }} catch (const dd::Skip&) {{}}\n  }}")
                    walk = (f"[&]() -> const std::vector<int>& {{ static const std::vector<int> kNone; try {{ auto it = {idx}.find({ocode}); "
                            f"return it == {idx}.end() ? kNone : it->second; }} catch (const dd::Skip&) {{ return kNone; }} }}()")
            if walk:
                # through the relation's index: only the instances the bound variable reaches (no n x n)
                loops.append(f"{indent}for (int {var} : {walk}) {{\n{indent}  if (!({ok})) continue;")
            else:
                loops.append(f"{indent}for (int {var} = 0; {var} < static_cast<int>(instances.size()); ++{var}) {{\n{indent}  if (!({ok})) continue;")
            env[b["var"]] = (var, kind)
            closes.insert(0, f"{indent}}}")
            indent += "  "
        env[""] = env[c["for"][0]["var"]]
        where = self.expr(c["where"], env, domain)[0] if c.get("where") else "true"
        cond, _ = self.expr(c["assert"]["expr"], env, domain)
        broken = f"({cond})" if c["assert"]["mode"] == "never" else f"!({cond})"
        values = {name: self.text_of(*self.expr(e, env, domain), domain) for name, e in c.get("values", {}).items()}
        msg = self.message(c["message"], env, domain, values)
        subject = env[c["for"][0]["var"]][0]
        body = (f"{indent}try {{\n{indent}  const bool w = {where};\n{indent}  const bool b = {broken};  // both, eagerly (IR.md, engine decision 1)\n{indent}  if (w && b) report({json.dumps(c['code'])}, {json.dumps(c['severity'])}, {subject}, {msg});\n"
                f"{indent}}} catch (const dd::Skip&) {{\n{indent}}}")
        return "\n".join([f"void Store::check_{index}() {{  // {c['code']}"] + prelude + loops + [body] + closes + ["}"])

    # ---- the whole ---------------------------------------------------------------------------------------------------
    def files(self) -> dict[str, str]:
        m = self.m
        accessors = [self.accessor(k) for k in m.order]
        for name, body, decl in accessors:
            self._add(name, body, decl)
        loaders = [self.loader(k) for k in m.order]
        resolvers = [self.resolver(k) for k in m.order]
        rules = [self.rules_of(k) for k in m.order]
        checks = [self.check(d, c, i) for i, (d, c) in enumerate(m.checks)]
        includes = "\n".join(f'#include "{ident(k.domain)}/{pascal(k.name)}.hpp"' for k in m.order)
        tables = "\n".join(f"  std::vector<{k.cpp}> {self.table(k)};" for k in m.order)
        relations = "\n".join(f"  dd::Relation {r.table};" for k in m.order for r in k.own_refs)
        decls = "\n".join(
            [f"  void load_{k.id[2:]}(int id, const dd::ojson& j);" for k in m.order]
            + [f"  void resolve_{k.id[2:]}(int id);" for k in m.order]
            + [f"  void rules_{k.id[2:]}(int id);" for k in m.order]
            + [f"  void check_{i}();" for i in range(len(m.checks))]
            + ["  " + d for d in self.decls])
        header = f"""// generated by driftdomain from the IR: the store of {', '.join(m.domains)}
#ifndef DD_GENERATED_STORE_HPP
#define DD_GENERATED_STORE_HPP

#include "dd_runtime.hpp"
{includes}

namespace dd_generated {{

using dd::Instance;

class Store : public dd::StoreBase {{
 public:
  /// Every instance of the document, each interned to its id in load order, its refs resolved.
  void load(const dd::ojson& doc);
  /// The free checks were made while loading; this adds every rule and every check of the domains.
  void check();

{tables}
{relations}

 private:
{decls}
}};

}}  // namespace dd_generated

#endif  // DD_GENERATED_STORE_HPP
"""
        kinds = "\n".join(f"    {{{json.dumps(k.qname)}, {self.kind_index(k)}}}," for k in m.order)
        dispatch = "\n".join(
            f"      case {self.kind_index(k)}: {self.table(k)}.emplace_back(); instances.back().index = {self.table(k)}.size() - 1; load_{k.id[2:]}(id, j); break;"
            for k in m.order)
        resolve = "\n".join(f"    case {self.kind_index(k)}: resolve_{k.id[2:]}(id); break;" for k in m.order)
        rule_dispatch = "\n".join(f"      case {self.kind_index(k)}: rules_{k.id[2:]}(id); break;" for k in m.order)
        calls = "\n".join(f"  {{ const auto t = std::chrono::steady_clock::now(); check_{i}(); "
                          f"check_times.emplace_back({json.dumps(c['code'])}, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count()); }}"
                          for i, (_, c) in enumerate(m.checks))
        parsers = "\n\n".join(code for _, code in self.parsers.values())
        source = f"""// generated by driftdomain from the IR: the store of {', '.join(m.domains)}
#include "dd_store.hpp"

#include <chrono>
#include <regex>
#include <set>

namespace dd_generated {{

namespace {{

{parsers}

}}  // namespace

void Store::load(const dd::ojson& doc) {{
  static const std::map<std::string, int> kKinds{{
{kinds}
  }};
  for (const auto& j : doc.at("instances")) {{
    Instance in;
    const std::string kind = j.value("kind", "");
    in.name = j.value("name", "");
    in.domain = kind.substr(0, kind.find(':'));
    if (j.contains("location")) {{
      in.file = j["location"].value("file", "");
      in.line = j["location"].value("line", 0L);
      in.located = true;
    }}
    if (j.contains("history") && j["history"].is_array()) for (const auto& h : j["history"]) in.history.push_back(h);
    auto k = kKinds.find(kind);
    in.kind = k == kKinds.end() ? -1 : k->second;
    const int id = static_cast<int>(instances.size());
    instances.push_back(in);
    byName.emplace(instances.back().qname(), id);
    switch (in.kind) {{
{dispatch}
      default: report("E-KIND-UNKNOWN", "error", id, in.name + " is of kind " + kind + ", which no loaded domain declares");
    }}
  }}
  for (int id = 0; id < static_cast<int>(instances.size()); ++id) {{
    Instance& in = instances[static_cast<std::size_t>(id)];
    switch (in.kind) {{
{resolve}
      default: break;
    }}
  }}
}}

void Store::check() {{
  const auto rules_start = std::chrono::steady_clock::now();
  for (int id = 0; id < static_cast<int>(instances.size()); ++id) {{
    switch (at(id).kind) {{
{rule_dispatch}
      default: break;
    }}
  }}
  check_times.emplace_back("rules", std::chrono::duration<double>(std::chrono::steady_clock::now() - rules_start).count());
{calls}
}}

{chr(10).join(self.helpers)}

{chr(10).join(loaders)}

{chr(10).join(resolvers)}

{chr(10).join(rules)}

{chr(10).join(checks)}

}}  // namespace dd_generated
"""
        return {"dd_store.hpp": header, "dd_store.cpp": source}
