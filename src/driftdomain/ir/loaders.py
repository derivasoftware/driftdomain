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

    UNKNOWN = ("  for (const auto& [key, v] : {of}.items()) if (!{known}.count(key)) report(\"E-ATTR-UNKNOWN\", \"error\", "
               "id, in.name + \" writes \" + key + \", which \" + {kind} + \" does not declare\");")

    def __init__(self, expressions: Expressions, parsers: Parsers):
        self.x: Expressions = expressions
        self.parsers: Parsers = parsers

    # ---- load ------------------------------------------------------------------------------------------------------
    def loader(self, k: Kind) -> str:
        """load_<k>: the instance's attributes parsed into its struct, its refs kept as written, its free checks."""
        lines = [f"void Store::load_{k.id[2:]}(int id, const drift::dd::store::Ojson& j) {{",
                 f"  {k.cpp}& o = {self.x.members.table(k)}.back();", "  Instance& in = instances[static_cast<std::size_t>(id)];",
                 "  o.name = in.name;", '  const drift::dd::store::Ojson attrs = j.contains("attributes") ? j["attributes"] : drift::dd::store::Ojson::object();',
                 '  const drift::dd::store::Ojson refs = j.contains("refs") ? j["refs"] : drift::dd::store::Ojson::object();']
        attrs = self.x.model.attributes(k)
        refs = self.x.model.refs(k)
        for a in attrs:
            lines += self.attribute_lines(a)
        lines.append("  for (const auto& [key, v] : attrs.items()) in.keys.insert(key);")
        lines.append("  for (const auto& [key, v] : refs.items()) if (v.is_array() && !v.empty()) in.keys.insert(key);")
        lines.append(f"  static const std::set<std::string> kAttrs{{{', '.join(json.dumps(a.name) for a in attrs)}}};")
        lines.append(self.UNKNOWN.format(of="attrs", known="kAttrs", kind=Names.string(k.qname)))
        lines.append(f"  static const std::set<std::string> kRefs{{{', '.join(json.dumps(r.name) for r in refs)}}};")
        lines.append(self.UNKNOWN.format(of="refs", known="kRefs", kind=Names.string(k.qname)))
        for r in refs:
            key = json.dumps(r.name)
            lines.append(f"  if (refs.contains({key}) && refs[{key}].is_array()) for (const auto& t : refs[{key}]) if (t.is_string()) "
                         f"in.written[{key}].push_back(t.get<std::string>());")
        lines += self.pattern_lines(k)
        lines.append("}")
        return "\n".join(lines)

    def attribute_lines(self, a: Attribute) -> list[str]:
        """One attribute parsed: E-ATTR-TYPE when its value is not of its type, E-ATTR-MISSING when a required one is
        absent, its default kept as present."""
        p = self.parsers.parser(a)
        key = json.dumps(a.name)
        assign = (f"{{ {CppTypes.value(a)} v; if ({p}(attrs[{key}], v)) {{ o.{Names.ident(a.name)} = v; in.present.insert({key}); }} else "
                  f"report(\"E-ATTR-TYPE\", \"error\", id, in.name + \".\" + {Names.string(a.name)} + \" is not a \" + "
                  f"{Names.string(a.type_text)}); }}")
        lines = [f"  if (attrs.contains({key}) && !attrs[{key}].is_null()) {assign}"]
        if a.has_default:
            lines.append(f"  else in.present.insert({key});")
        elif not a.optional:
            lines.append(f"  else report(\"E-ATTR-MISSING\", \"error\", id, in.name + \" lacks \" + {Names.string(a.name)});")
        return lines

    def pattern_lines(self, k: Kind) -> list[str]:
        """E-NAME-PATTERN, when the kind or an ancestor has a name pattern."""
        pat = self.x.model.pattern(k)
        if not pat:
            return []
        return [f"  static const std::regex kPattern({Names.string(pat)});",
                f"  if (!std::regex_search(in.name, kPattern)) report(\"E-NAME-PATTERN\", \"error\", id, in.name + "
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
        lines.append("  instances[static_cast<std::size_t>(id)].written.clear();  // resolved: the relation tables hold them now")
        lines.append("}")
        return "\n".join(lines)

    def ref_lines(self, r: Ref) -> list[str]:
        """One ref: E-MULTIPLICITY, then each name it writes resolved, N-REF-OPEN or E-REF-KIND when it cannot be."""
        tdom = r.target.split("|")[0].split(":")[0]
        written = f"instances[static_cast<std::size_t>(id)].written[{json.dumps(r.name)}]"
        mx = "*" if r.max is None else str(r.max)
        over = "" if r.max is None else f" || {written}.size() > {r.max}"
        under = f"{written}.size() < {r.min}" if r.min > 0 else "false"
        ok = " || ".join(f"at(to).kind == {self.x.members.kind_index(c)}" for c in self.x.model.concrete(r.target)) or "false"
        name = Names.string(r.name)
        return [f"  if ({under}{over}) report(\"E-MULTIPLICITY\", \"error\", id, n + \".\" + {name} + "
                f"\" has \" + std::to_string({written}.size()) + \" targets, outside [{r.min}..{mx}]\");",
                f"  for (const auto& t : {written}) {{\n"
                f"    const std::string q = t.find(':') == std::string::npos ? std::string({json.dumps(tdom + ':')}) + t : t;\n"
                f"    auto it = byName.find(q);\n"
                f"    if (it == byName.end()) {{ report(\"N-REF-OPEN\", \"note\", id, n + \".\" + {name} + \" names \" + t + \", which nothing loaded declares\"); continue; }}\n"
                f"    const int to = it->second;\n"
                f"    if (!({ok})) {{ report(\"E-REF-KIND\", \"error\", id, n + \".\" + {name} + \" names \" + t + \", which is no \" + {Names.string(r.target)}); continue; }}\n"
                f"    {r.table}.add(id, to);\n  }}"]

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
