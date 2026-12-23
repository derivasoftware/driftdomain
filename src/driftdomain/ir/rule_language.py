"""The rules and definitions a document writes, evaluated by a generated store (DS-960, phase 4)."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.kind import Kind
from driftdomain.ir.members import Members
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names
from driftdomain.ir.ref import Ref


class RuleLanguage:
    """rule_language(): the store fills store::rules::Tables in memory, as the engine's RuleTables does (the loaded
    kinds and refs as constants, each instance's attributes and refs as written and their targets as resolved), reads
    each formula's clauses from its kind's table, as the engine's RuleLanguage reads its values, and reports what
    store::rules::Rules finds on the formula's instance. Nothing when no kind has a clause attribute."""

    def __init__(self, model: Model, members: Members):
        self.model: Model = model
        self.members: Members = members

    def any(self) -> bool:
        """Whether a document can write a rule or a definition: a loaded kind has a for or an if clause."""
        return bool(self.formulas())

    def formulas(self) -> list[Kind]:
        """The kinds an instance of which is a rule (a for clause) or a definition (an if clause), in the model's order."""
        return [k for k in self.model.order
                if not k.abstract and any(a.clause in ("for", "if") for a in self.model.attributes(k))]

    def refs(self) -> list[Ref]:
        """Every ref of a loaded kind, each once, in the order the kinds are."""
        out: list[Ref] = []
        for k in self.model.order:
            for r in self.model.refs(k):
                if not any(r is o for o in out):
                    out.append(r)
        return out

    def capture(self) -> str:
        """Load's lines keeping what an instance writes that the typed tables do not: its attributes and its refs' order.
        After the instance's loader has read them, so they are moved out of the document, not copied (DS-1133)."""
        if not self.any():
            return ""
        return ("    if (auto a = j.find(\"attributes\"); a != j.end() && a->is_object()) rule_written.push_back(std::move(*a));\n"
                "    else rule_written.push_back(drift::dd::store::Ojson::object());\n"
                "    rule_refs.emplace_back();\n"
                "    if (const auto r = j.find(\"refs\"); r != j.end() && r->is_object()) for (const auto& w : r->items()) "
                "rule_refs.back().push_back(w.key());\n"
                "    if (auto c = j.find(\"clauses\"); c != j.end()) rule_clauses.emplace(rule_written.size() - 1, std::move(*c));\n")

    def kinds(self) -> str:
        """The kinds as Tables writes them: word, parent, attributes, refs by name."""
        order = self.model.order
        refs = self.refs()
        lines = []
        for k in order:
            parent = self.model.kinds.get(k.parent) if k.parent else None
            p = order.index(parent) if parent in order else -1
            fields = ", ".join(self.field(a) for a in self.model.attributes(k))
            by_name: dict[str, int] = {}
            for r in self.model.refs(k):
                by_name.setdefault(r.name, next(i for i, o in enumerate(refs) if o is r))
            named = ", ".join(f"{{{json.dumps(n)}, {i}}}" for n, i in by_name.items())
            word = k.name.rsplit(".", 1)[-1]
            lines.append(f"    {{{json.dumps(word)}, {p}, {{{fields}}}, {{{named}}}}},")
        return "\n".join(lines)

    @staticmethod
    def field(a: Attribute) -> str:
        """An attribute as TableField: its name, a flag when bool, closed with its values when an enum."""
        flag = "true" if a.enum is None and a.type == "bool" else "false"
        closed = "true" if a.enum is not None else "false"
        values = ", ".join(json.dumps(v) for v in (a.enum.values if a.enum is not None else []))
        return f"{{{json.dumps(a.name)}, {flag}, {closed}, {{{values}}}}}"

    def ref_rows(self) -> str:
        """The refs as Tables writes them: name, inverse, contains, any kind, the loaded kinds its end names."""
        order = self.model.order
        lines = []
        for r in self.refs():
            targets = [] if r.target == "*" else [order.index(self.model.kinds[t]) for t in r.target.split("|")
                                                  if t in self.model.kinds and self.model.kinds[t] in order]
            any_kind = "true" if r.target == "*" else "false"
            contains = "true" if r.base == "contains" else "false"
            lines.append(f"    {{{json.dumps(r.name)}, {json.dumps(r.inverse or '')}, {contains}, {any_kind}, "
                         f"{{{', '.join(str(t) for t in targets)}}}}},")
        return "\n".join(lines)

    def tables(self) -> str:
        """Each kind's refs by name, to the pairs of the table that holds them."""
        entries = []
        for k in self.model.order:
            seen = set()
            for r in self.model.refs(k):
                if r.name in seen:
                    continue
                seen.add(r.name)
                entries.append(f"    {{{{{self.members.kind_index(k)}, {json.dumps(r.name)}}}, &{r.table}}},")
        return "\n".join(entries)

    def read(self, k: Kind) -> str:
        """A formula's case: its clauses from its typed value, as the engine reads its values."""
        lines = [f"      case {self.members.kind_index(k)}: {{",
                 f"        const auto& v = {self.members.table(k)}[in.index];"]
        clauses = [a for a in self.model.attributes(k) if a.clause]
        rule = any(a.clause == "for" for a in clauses)
        for a in clauses:
            member = f"v.{Names.member(a.name)}"
            if a.clause == "parameters":
                lines.append(f"        for (const auto& p : {member}) w.parameters.push_back(p);")
            elif a.optional:
                lines.append(f"        if ({member}) w.clauses[{json.dumps(a.clause)}] = *{member};")
            else:
                lines.append(f"        w.clauses[{json.dumps(a.clause)}] = {member};")
        lines += [f"        w.rule = {'true' if rule else 'false'};", "        break;", "      }"]
        return "\n".join(lines)

    def code(self) -> tuple[str, str]:
        """rule_language()'s body and declaration; empty when no kind has a clause attribute."""
        if not self.any():
            return "", ""
        cases = "\n".join(self.read(k) for k in self.formulas())
        body = f"""// the rules and definitions the document writes, as the engine's RuleLanguage evaluates them (DS-960)
void Store::rule_language() {{
  std::vector<drift::dd::store::rules::Written> written;
  std::map<std::string, int> about;  // a formula's id -> its instance
  // each instance by its name, the first of a name: the one TableFacts reads by that name, so a finding is placed on the
  // instance the rule bound (DS-1016)
  std::map<std::string, int> named;
  for (int id = 0; id < static_cast<int>(instances.size()); ++id) {{
    const Instance& in = at(id);
    named.emplace(in.name, id);
    drift::dd::store::rules::Written w;
    switch (in.kind) {{
{cases}
      default: continue;
    }}
    w.id = in.name;
    const auto lines = rule_clauses.find(static_cast<std::size_t>(id));  // where its parts are written (DS-1019)
    if (lines != rule_clauses.end()) w.lines = drift::dd::store::rules::ClauseLines::of(lines->second);
    about.emplace(w.id, id);
    written.push_back(std::move(w));
  }}
  if (written.empty()) return;
  drift::dd::store::rules::Tables tables;
  tables.kinds = {{
{self.kinds()}
  }};
  tables.refs = {{
{self.ref_rows()}
  }};
  const std::map<std::pair<int, std::string>, const drift::dd::store::Relation*> held_by{{  // this store's own tables: no static
{self.tables()}
  }};
  std::map<const drift::dd::store::Relation*, std::unordered_map<int, std::vector<int>>> targets;  // each table's, as written
  for (const auto& held : held_by)
    if (!targets.count(held.second)) {{
      auto& by = targets[held.second];
      for (const auto& row : held.second->rows) by[row.first].push_back(row.second);
    }}
  tables.instances.reserve(instances.size());
  for (int id = 0; id < static_cast<int>(instances.size()); ++id) {{
    const Instance& in = at(id);
    drift::dd::store::rules::TableInstance t;
    t.name = in.name;
    t.kind = in.kind;
    for (const auto& a : rule_written[static_cast<std::size_t>(id)].items())
      t.attributes.emplace(a.key(), drift::dd::store::rules::TableValues::of(a.value()));
    if (in.kind >= 0)
      for (const std::string& r : rule_refs[static_cast<std::size_t>(id)]) {{
        const auto held = held_by.find({{in.kind, r}});
        if (held == held_by.end()) continue;
        const auto& by = targets[held->second];
        const auto to = by.find(id);
        if (to != by.end()) t.refs.emplace_back(r, to->second);
      }}
    tables.instances.push_back(std::move(t));
  }}
  const drift::dd::store::rules::TableFacts facts(tables);
  const drift::dd::store::rules::Rules rules(facts, written);
  for (const auto& f : rules.findings()) {{
    const int subject = about.at(f.subject);
    const std::string severity = f.code.rfind("W-", 0) == 0 ? "warning" : "error";
    if (!f.place.file.empty()) {{  // on the part it is about, where the clause lines say it is written (DS-1019)
      report_placed(f.code, severity, subject, f.place.file, f.place.line, f.message);
      continue;
    }}
    const auto placed = named.find(f.at);
    report_at(f.code, severity, subject, placed == named.end() ? subject : placed->second, f.message);
  }}
}}"""
        return body, "void rule_language();"
