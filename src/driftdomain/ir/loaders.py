"""What the generated store does per kind: load an instance, resolve its refs, run its rules."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.expressions import Expressions
from driftdomain.ir.kind import Kind
from driftdomain.ir.names import Names
from driftdomain.ir.parsers import Parsers
from driftdomain.ir.ref import Ref


class Loaders:
    """The members load_<k>, resolve_<k> and rules_<k> of each kind, with the core's free checks they make."""

    # each key written, numbered in the store's key table (written() reads them); one its kind does not declare kept
    UNKNOWN = ("  for (const auto& [key, v] : {of}.items()) {{\n    const int k = Store::key(key);\n{keep}"
               "    if (!{known}.count(k)) in.unknown.push_back(key);\n  }}")

    def __init__(self, expressions: Expressions, parsers: Parsers):
        self.x: Expressions = expressions
        self.parsers: Parsers = parsers

    # ---- load ------------------------------------------------------------------------------------------------------
    def loader(self, k: Kind) -> str:
        """load_<k>: the instance's attributes parsed into its struct, its refs kept as written, and what its free checks
        read of both (free_of)."""
        lines = [f"void Store::load_{k.id[2:]}(int id, const drift::dd::store::Ojson& j) {{",
                 f"  {k.cpp}& o = {self.x.members.table(k)}.back();", "  Instance& in = instances[static_cast<std::size_t>(id)];",
                 "  o.name = in.name;" if self.x.model.named(k) else "  static_cast<void>(o);",
                 # read where the document holds them, never copied (DS-1133)
                 "  static const drift::dd::store::Ojson kNone = drift::dd::store::Ojson::object();",
                 '  const auto written_attrs = j.find("attributes");',
                 "  const drift::dd::store::Ojson& attrs = written_attrs != j.end() ? *written_attrs : kNone;",
                 '  const auto written_refs = j.find("refs");',
                 "  const drift::dd::store::Ojson& refs = written_refs != j.end() ? *written_refs : kNone;"]
        attrs = self.x.model.attributes(k)
        refs = self.x.model.refs(k)
        for a in attrs:
            lines += self.attribute_lines(a)
        lines.append(f"  static const drift::dd::store::KeySet kAttrs{{{self.numbered(attrs)}}};")
        lines.append(self.UNKNOWN.format(of="attrs", known="kAttrs", keep="    in.keys.insert(k);\n"))
        lines.append(f"  static const drift::dd::store::KeySet kRefs{{{self.numbered(refs)}}};")
        lines.append(self.UNKNOWN.format(of="refs", known="kRefs", keep=(
            "    if (v.is_array() && !v.empty()) {\n      if (in.keys.count(k)) both.insert({id, k});  // an attribute of its name too\n"
            "      in.keys.insert(k);\n    }\n")))
        for r in refs:
            key = json.dumps(r.name)
            lines.append(f"  if (const auto r = refs.find({key}); r != refs.end() && r->is_array()) for (const auto& t : *r) if (t.is_string()) "
                         f"in.written[{key}].push_back(t.get<std::string>());")
        lines.append("}")
        return "\n".join(lines)

    def free_of(self, k: Kind) -> str:
        """free_<k>: the free checks of what an instance writes, from what the store holds of it, so they can be made
        again after it changes (DS-1363): E-ATTR-TYPE for a value that is not of its type, E-ATTR-MISSING for a required
        attribute with none, E-ATTR-UNKNOWN, E-NAME-PATTERN."""
        lines = [f"void Store::free_{k.id[2:]}(int id) {{", "  const Instance& in = at(id);"]
        for a in self.x.model.attributes(k):
            missing = "" if a.has_default or a.optional else (
                f"\n  else if (!in.present.count({self.number(a.name)})) report(\"E-ATTR-MISSING\", \"error\", id, in.name + "
                f"\" lacks \" + {Names.string(a.name)});")
            lines.append(f"  if (!refused.empty() && refused.count({{id, {self.number(a.name)}}})) report(\"E-ATTR-TYPE\", \"error\", id, in.name + "
                         f"\".\" + {Names.string(a.name)} + \" is not a \" + {Names.string(a.type_text)});{missing}")
        lines.append("  for (const std::string& key : in.unknown) report(\"E-ATTR-UNKNOWN\", \"error\", id, in.name + \" writes \" + key + "
                     f"\", which \" + {Names.string(k.qname)} + \" does not declare\");")
        lines += self.pattern_lines(k)
        lines.append("}")
        return "\n".join(lines)

    def attribute_lines(self, a: Attribute) -> list[str]:
        """One attribute parsed: kept as refused when its value is not of its type, its default kept as present."""
        p = self.parsers.parser(a)
        key = json.dumps(a.name)
        number = self.number(a.name)
        refused = f"refused.insert({{id, {number}}});"
        if a.closed:  # the values its enum does not hold, kept for outside() (DS-1109)
            held = ", ".join(json.dumps(v) for v in a.closed.values)
            refused = (f"{{ {refused} in.outside[{key}] = drift::dd::store::Values::outside(*w, std::vector<std::string>{{{held}}}); }}")
        assign = (f"{{ {CppTypes.value(a)} v; if ({p}(*w, v)) {{ o.{Names.member(a.name)} = std::move(v); in.present.insert({number}); }} else "
                  f"{refused} }}")
        lines = [f"  if (const auto w = attrs.find({key}); w != attrs.end() && !w->is_null()) {assign}"]
        if a.has_default:
            lines.append(f"  else in.present.insert({number});")
        return lines

    def number(self, name: str) -> str:
        """The name's number in the store's key table, the name beside it for the reader."""
        return f"{self.x.model.key(name)} /* {name} */"

    def numbered(self, members: list) -> str:
        return ", ".join(self.number(m.name) for m in members)

    def pattern_lines(self, k: Kind) -> list[str]:
        """E-NAME-PATTERN, when the kind or an ancestor has a name pattern: over the name's local part, so an instance of
        another spec (alpha:REQ-00001-1) is held to it as one of this one (DS-957)."""
        pat = self.x.model.pattern(k)
        if not pat:
            return []
        return [f"  static const std::regex kPattern({Names.string(pat)});",
                f"  if (!std::regex_search(drift::dd::store::QualifiedRoot::local(in.name), kPattern)) report(\"E-NAME-PATTERN\", \"error\", id, in.name + "
                f"\" does not match \" + {Names.string(pat)});"]

    # ---- resolve ---------------------------------------------------------------------------------------------------
    def resolver(self, k: Kind) -> str:
        """The refs of one instance of k resolved into their relation tables, with their free checks."""
        lines = [f"void Store::resolve_{k.id[2:]}(int id) {{", f"  const {k.cpp}& o = {self.x.members.table(k)}[at(id).index];",
                 "  const std::string& n = at(id).name;", "  (void)o;", "  (void)n;"]
        for r in self.x.model.refs(k):
            lines += self.ref_lines(r)
        for attr, edges in self.x.model.transitions(k):
            lines.append(self.transition_lines(attr, edges))
        lines.append("}")
        return "\n".join(lines)

    def ref_lines(self, r: Ref) -> list[str]:
        """One ref: E-MULTIPLICITY, then each name it writes resolved, N-REF-OPEN or E-REF-KIND when it cannot be."""
        written = f"instances[static_cast<std::size_t>(id)].written[{json.dumps(r.name)}]"
        mx = "*" if r.max is None else str(r.max)
        over = "" if r.max is None else f" || {written}.size() > {r.max}"
        under = f"{written}.size() < {r.min}" if r.min > 0 else "false"
        name = Names.string(r.name)
        return [f"  if ({under}{over}) report(\"E-MULTIPLICITY\", \"error\", id, n + \".\" + {name} + "
                f"\" has \" + std::to_string({written}.size()) + \" targets, outside [{r.min}..{mx}]\");",
                f"  for (const auto& t : {written}) {{\n"
                f"{self.revision_lines(r)}"
                f"{self.resolve_lines(r)}"
                f"    if (to < 0 && external(t)) continue;  // a name in a domain not loaded: listed as not read (DS-1004)\n"
                f"    if (to < 0) {{ open.insert(t); report(\"N-REF-OPEN\", \"note\", id, n + \".\" + {name} + \" names \" + t + \", which nothing loaded declares\"); continue; }}\n"
                f"    if (!({self.accepts(r)})) {{ report(\"E-REF-KIND\", \"error\", id, n + \".\" + {name} + \" names \" + t + \", which is no \" + {Names.string(r.target)}); continue; }}\n"
                f"    {r.table}.add(id, to);\n  }}"]

    @staticmethod
    def domains(r: Ref) -> list[str]:
        """The domains a bare name a ref writes is looked in, each once, in the order its kinds are named: for *, the
        declaring kind's (DS-956, the engine's FreeChecks::resolved)."""
        if r.target == "*":
            return [r.owner.split(":")[0]]
        out: list[str] = []
        for t in r.target.split("|"):
            d = t.split(":")[0]
            if d not in out:
                out.append(d)
        return out

    def revision_lines(self, r: Ref) -> str:
        """A name written against a ref to kinds whose names carry a revision (FreeChecks::revisioned, DS-961): one
        that is no pinned name is E-REF-UNPINNED and relates nothing, when the ref names only such kinds or one of
        that base is loaded; a pinned one whose base is loaded at another revision is W-REVISION-DRIFT and relates to
        the highest loaded. Anything else goes on as a name."""
        split = self.revision_split(r)
        if not split:
            return ""
        cut, unpinned, domains = split
        lines = [
            "    {",
            cut.rstrip("\n"),
            f"      if (cut == std::string::npos && ({unpinned})) {{",
            '        report("E-REF-UNPINNED", "error", id, n + " refers to " + t + " without a revision; write " + t + "-<revision>");',
            "        continue;",
            "      }",
            f"      const int to = cut == std::string::npos ? -1 : revisions.latest(t.substr(0, cut), {domains});",
            '      if (to >= 0 && (!root(t).empty() ? t : at(to).domain + ":" + t) != at(to).qname() &&',
            f"          ({self.accepts(r)})) {{",
            '        report("W-REVISION-DRIFT", "warning", id, n + " refers to " + t + " but the workspace declares " + at(to).name + '
            '": the link is behind the artefact");',
            f"        {r.table}.add(id, to);",
            "        continue;",
            "      }",
            "    }",
        ]
        return "\n".join(lines) + "\n"

    def revision_split(self, r: Ref) -> tuple[str, str, str] | None:
        """For a ref to kinds whose names carry a revision: the lines that find where a name's starts (`cut`), what makes
        one with none unpinned, and the domains its base is looked in; None for any other ref."""
        named = [self.x.model.kinds[t] for t in r.target.split("|") if t in self.x.model.kinds]
        carried = [k for k in named if self.x.model.revision(k)]
        if not carried:
            return None
        every = len(carried) == len(r.target.split("|"))
        kinds = ", ".join(str(self.x.members.kind_index(k)) for k in carried)
        domains = "{" + ", ".join(json.dumps(d) for d in self.domains(r)) + "}"
        cut = ("      std::size_t cut = std::string::npos;\n"
               f"      for (int k : {{{kinds}}}) if (cut == std::string::npos) cut = revisions.pinned(k, t);\n")
        return cut, "true" if every else f"revisions.latest(t, {domains}) >= 0", domains

    def resolve_lines(self, r: Ref) -> str:
        """`to`: the instance a written name `t` names, -1 when nothing loaded declares it. A name with a domain prefix
        (the one split rule: a path's :: is none) is looked up as written; a bare one in each of the ref's domains in
        turn, the first that declares it. Of the instances a name names, the one of a kind the ref takes (DS-957)."""
        bare = []
        for d in self.domains(r):
            find = f"to = lookup(std::string({json.dumps(d + ':')}) + t, takes);"
            bare.append(f"      {find}" if not bare else f"      if (to < 0) {find}")
        return (f"    const auto takes = [&](int to) {{ static_cast<void>(to); return {self.accepts(r)}; }};\n"
                "    int to = -1;\n"
                "    if (!root(t).empty()) {\n"
                "      to = lookup(t, takes);\n"
                "    } else {\n" + "\n".join(bare) + "\n    }\n")

    def accepts(self, r: Ref) -> str:
        """Whether instance `to` is of a kind the ref takes: any kind for *; a loaded kind that is or descends from one
        it names; for a named kind nothing loaded declares, an instance of an unloaded kind of that kind's domain
        (the engine's Model::accepts)."""
        if r.target == "*":
            return "true"
        ok = [f"at(to).kind == {self.x.members.kind_index(c)}" for c in self.x.model.concrete(r.target)]
        for t in r.target.split("|"):
            if t not in self.x.model.kinds:
                ok.append(f"(at(to).kind < 0 && at(to).domain == {json.dumps(t.split(':')[0])})")
        return " || ".join(ok) or "false"

    @staticmethod
    def transition_lines(attr: str, edges: set) -> str:
        """E-TRANSITION: each move of the attribute through the instance's history that its transitions do not allow."""
        allowed = ", ".join(f"{{{json.dumps(a)}, {json.dumps(b)}}}" for a, b in sorted(edges))
        key = json.dumps(attr)
        return (f"  {{\n    static const std::set<std::pair<std::string, std::string>> kEdges{{{allowed}}};\n"
                f"    const auto& h = at(id).history;\n"
                f"    for (std::size_t i = 1; i < h.size(); ++i) {{\n"
                f"      if (!h[i - 1].contains({key}) || !h[i].contains({key})) continue;\n"
                f"      const auto& a = h[i - 1][{key}]; const auto& b = h[i][{key}];\n"
                f"      if (!a.is_string() || !b.is_string() || a == b) continue;\n"
                f"      if (!kEdges.count({{a.get<std::string>(), b.get<std::string>()}})) report(\"E-TRANSITION\", \"error\", id, n + \".\" + "
                f"{Names.string(attr)} + \" goes from \" + a.get<std::string>() + \" to \" + b.get<std::string>() + \", which its transitions do not allow\");\n"
                f"    }}\n  }}")

    # ---- rules -----------------------------------------------------------------------------------------------------
    def rules_of(self, k: Kind) -> str:
        """rules_<k>: every rule an instance of k runs, a finding when it does not hold, skipped on an absent read."""
        lines = [f"void Store::rules_{k.id[2:]}(int id) {{", "  (void)id;"]
        env = {"": ("id", k.qname)}
        for r in self.x.model.rules(k):
            cond, _ = self.x.expr(r.expr, env, r.domain)
            msg = self.x.message(r.message or "{name} breaks {rule}", env, r.domain, {"rule": Names.string(r.label)})
            lines.append(f"  try {{\n    if (!({cond})) report({json.dumps(r.code)}, {json.dumps(r.severity)}, id, {msg});\n"
                         f"  }} catch (const drift::dd::store::Skip&) {{\n  }}")
        lines.append("}")
        return "\n".join(lines)
