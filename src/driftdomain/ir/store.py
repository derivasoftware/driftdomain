"""The store of a loaded set of domains, as generated C++."""
from __future__ import annotations

import json

from driftdomain.ir.checks import Checks
from driftdomain.ir.edits import Edits
from driftdomain.ir.expressions import Expressions
from driftdomain.ir.held import Held
from driftdomain.ir.kind import Kind
from driftdomain.ir.loaders import Loaders
from driftdomain.ir.members import Members
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names
from driftdomain.ir.parsers import Parsers
from driftdomain.ir.reopening import Reopening
from driftdomain.ir.rule_language import RuleLanguage


class Store:
    """dd_store.hpp and dd_store.cpp: a typed table per entity, the instances interned to ints in load order, a
    relation table per ref indexed both ways, the core's free checks, every rule and every check of the domains
    compiled to typed C++ from the IR's expression trees, and the findings document."""

    def __init__(self, model: Model, live: bool = False):
        self.model: Model = model
        self.live: bool = live  # with the members its C layer edits it through (Edits, DS-1363)
        self.members: Members = Members(model)
        self.parsers: Parsers = Parsers()
        self.x: Expressions = Expressions(model, self.members)
        self.loaders: Loaders = Loaders(self.x, self.parsers)
        self.checks: Checks = Checks(self.x)
        self.held: Held = Held(model, self.members)
        self.language: RuleLanguage = RuleLanguage(model, self.members)
        self.edits: Edits = Edits(self.loaders, self.language.any())
        self.edit_decls: str = ""

    def files(self) -> dict[str, str]:
        """The store's two files, by name."""
        m = self.model
        for name, body, decl in [self.members.accessor(k) for k in m.order]:
            self.members.add(name, body, decl)
        for body, decl in zip(*self.held.code()):
            self.members.add("", body, decl)
        body, decl = self.language.code()
        if body:
            self.members.add("rule_language", body, decl)
        parts = {
            "loaders": [self.loaders.loader(k) for k in m.order],
            "frees": [self.loaders.free_of(k) for k in m.order],
            "resolvers": [self.loaders.resolver(k) for k in m.order],
            "rules": [self.loaders.rules_of(k) for k in m.order],
            "checks": [self.checks.check(d, c, i) for i, (d, c) in enumerate(m.checks)],
        }
        edits, self.edit_decls = self.edits.code() if self.live else ("", "")
        return {"dd_store.hpp": self.header(), "dd_store.cpp": self.source(parts, edits)}

    def reserve(self) -> str:
        """Every container load fills, sized once before it: the instances, their names and findings by the document's
        count, each kind's table by its own (one counting pass), each relation's indexes by the instances; so no
        container grows by reallocating while the document loads."""
        m = self.model
        tables = "".join(f"    {self.members.table(k)}.reserve(per[{self.members.kind_index(k)}]);\n" for k in m.order)
        relations = "".join(f"  {r.table}.reserve(all.size());\n" for k in m.order for r in k.own_refs)
        return ("  auto& all = (merged ? *merged : doc).at(\"instances\");  // as read: one per instance\n"
                "  instances.reserve(all.size());\n  byName.reserve(all.size());\n  findings.reserve(all.size());\n"
                f"  {{\n    std::vector<std::size_t> per({len(m.order)}, 0);\n"
                "    for (const auto& j : all) {\n      const int k = kind_id(j.value(\"kind\", \"\"));\n"
                "      if (k >= 0) ++per[static_cast<std::size_t>(k)];\n    }\n"
                f"{tables}  }}\n{relations}")

    def _per_kind(self, line: str) -> list[str]:
        return [line.format(k=k.id[2:], i=self.members.kind_index(k), t=self.members.table(k)) for k in self.model.order]

    def header(self) -> str:
        """dd_store.hpp: the Store class, its tables, its relations and its members."""
        m = self.model
        includes = "\n".join(f'#include "{Names.ident(k.domain)}/{Names.pascal(k.name)}.hpp"' for k in m.order)
        tables = "\n".join(f"  std::vector<{k.cpp}> {self.members.table(k)};" for k in m.order)
        relations = "\n".join(f"  drift::dd::store::Relation {r.table};" for k in m.order for r in k.own_refs)
        rule_includes = ("#include \"drift/dd/store/rules/Rules.hpp\"\n#include \"drift/dd/store/rules/TableFacts.hpp\"\n"
                         "#include \"drift/dd/store/rules/TableValues.hpp\"\n#include <unordered_map>\n") if self.language.any() else ""
        live_includes = '#include "drift/dd/store/Field.hpp"\n#include "drift/dd/store/KindRow.hpp"\n' if self.live else ""
        decls = "\n".join(
            self._per_kind("  void load_{k}(int id, const drift::dd::store::Ojson& j);") + self._per_kind("  void resolve_{k}(int id);")
            + self._per_kind("  void free_{k}(int id);") + self._per_kind("  void rules_{k}(int id);") + [f"  void check_{i}();" for i in range(len(m.checks))]
            + ["  " + d for d in self.members.decls])
        return f"""// the store of {', '.join(m.domains)}
#ifndef DD_GENERATED_STORE_HPP
#define DD_GENERATED_STORE_HPP

#include "drift/dd/store/Cycles.hpp"
#include "drift/dd/store/Group.hpp"
#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Relation.hpp"
#include "drift/dd/store/Reopenings.hpp"
#include "drift/dd/store/Skip.hpp"
#include "drift/dd/store/StoreBase.hpp"
#include "drift/dd/store/Values.hpp"
{live_includes}{rule_includes}{includes}

namespace dd_generated {{

using drift::dd::store::Instance;

class Store : public drift::dd::store::StoreBase {{
 public:
  /// What the domains declare of their names, codes and severities; no instance.
  Store();
  /// Every instance of the document, each interned to its id in load order, its refs resolved: read, the free checks
  /// and resolve. The document is taken whole: what the store keeps of it is moved out, not copied (DS-1133).
  void load(drift::dd::store::Ojson doc);
  /// Every instance of the document added to those the store holds, its refs as written (DS-1363).
  void read(drift::dd::store::Ojson doc);
  /// One instance added; its id. An instance of an abstract kind is refused (std::runtime_error).
  int take(drift::dd::store::Ojson& j);
  /// The free checks of what each instance writes, from what the store holds of it.
  void free_checks();
  /// Each ref's names resolved into its relation, with their free checks; then the held values.
  void resolve();
  /// The id of a kind by its qualified name, or -1.
  static int kind_id(const std::string& kind);
  /// A member name's number in the key table, by which an instance's present and keys hold it; -1 for a name no
  /// kind declares (DS-1133).
  static int key(const std::string& name);
  /// The free checks were made while loading; this adds every rule and every check of the domains.
  void check();
{self.edit_decls}
{tables}
{relations}
{"  std::vector<drift::dd::store::Ojson> rule_written;  ///< each instance's attributes as written, for the rule language" + chr(10) + "  std::vector<std::vector<std::string>> rule_refs;  ///< each instance's refs, in the order written" + chr(10) + "  std::map<std::size_t, drift::dd::store::Ojson> rule_clauses;  ///< a formula's clause lines, by instance (DS-1019)" if self.language.any() else ""}

 private:
{decls}
}};

}}  // namespace dd_generated

#endif  // DD_GENERATED_STORE_HPP
"""

    def load_case(self, k: Kind) -> str:
        """A kind's case in load's dispatch: its instance parsed into its table; an abstract kind's refused, as the
        engine's InstanceLoader refuses it (DS-974)."""
        i, t, name = self.members.kind_index(k), self.members.table(k), k.id[2:]
        if k.abstract:
            return (f"    case {i}: throw std::runtime_error(\"instance \" + in.name + \" is of \" + kind + "
                    f"\", which is abstract: an instance is of a kind derived from it\");")
        return f"    case {i}: {t}.emplace_back(); instances.back().index = {t}.size() - 1; load_{name}(id, j); break;"

    def source(self, parts: dict[str, list[str]], edits: str = "") -> str:
        """dd_store.cpp: the parse functions, load and check, every member, and the C layer's (`edits`)."""
        m = self.model
        kinds = "\n".join(f"    {{{json.dumps(k.qname)}, {self.members.kind_index(k)}}}," for k in m.order)
        loaded = ", ".join(json.dumps(d) for d in sorted({k.qname.split(":")[0] for k in m.order}))
        # the domains a layer's extend names and does not load, listed first, as the engine's IrLoader notes them
        externals = "".join(f"  unread({json.dumps(d)});\n" for d in m.externals)
        renames = ", ".join(f"{{{{{json.dumps(d)}, {json.dumps(core)}}}, {{{json.dumps(code)}, {json.dumps(sev)}}}}}"
                            for (d, core), (code, sev) in m.renames.items())
        severities = ", ".join(f"{{{json.dumps(name)}, {{{'true' if fails else 'false'}, {'true' if apart else 'false'}}}}}"
                               for name, (fails, apart) in sorted(m.severities.items()))
        dispatch = "\n".join(self.load_case(k) for k in m.order)
        key_names = ", ".join(json.dumps(n) for n in m.keys)  # numbered in name order: Store::key searches them
        free_dispatch = "\n".join(self._per_kind("      case {i}: free_{k}(id); break;"))
        reserve = self.reserve()
        reopen_before, reopen_after = Reopening(m).code()
        resolve = "\n".join(self._per_kind("      case {i}: resolve_{k}(id); break;"))
        # the kinds whose names carry a revision, and each base's latest, before any ref is resolved (DS-961)
        carried = [(k, m.pattern(k), m.revision(k)) for k in m.order if m.revision(k)]
        carry = "".join(f"  revisions.carry({self.members.kind_index(k)}, {json.dumps(p)}, {json.dumps(r)});\n" for k, p, r in carried)
        index = "  revisions.index(instances);\n" if carried else ""
        # each instance's targets and sources sorted and each once, as the engine navigates them (DS-964)
        settle = "\n".join(f"  {r.table}.settle();" for k in m.order for r in k.own_refs)
        rule_dispatch = "\n".join(self._per_kind("      case {i}: rules_{k}(id); break;"))
        calls = "\n".join(f"  {{ const auto t = std::chrono::steady_clock::now(); check_{i}(); "
                          f"check_times.emplace_back({json.dumps(c['code'])}, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count()); }}"
                          for i, (_, c) in enumerate(m.checks))
        members = "\n\n".join("\n".join(parts[p]) for p in ("loaders", "frees", "resolvers", "rules", "checks"))
        return f"""// the store of {', '.join(m.domains)}
#include "dd_store.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <regex>
#include <set>
#include <stdexcept>
#include <string_view>

namespace dd_generated {{

{self.parsers.code()}

int Store::key(const std::string& name) {{
  static constexpr std::array<std::string_view, {len(m.keys)}> kKeys{{{{{key_names}}}}};
  const auto at = std::lower_bound(kKeys.begin(), kKeys.end(), std::string_view(name));
  return at != kKeys.end() && *at == name ? static_cast<int>(at - kKeys.begin()) : -1;
}}

int Store::kind_id(const std::string& kind) {{
  static const std::map<std::string, int> kKinds{{
{kinds}
  }};
  const auto k = kKinds.find(kind);
  return k == kKinds.end() ? -1 : k->second;
}}

Store::Store() {{
  loaded = {{{loaded}}};  // the domains that declare a kind
  renames = {{{renames}}};  // a domain's own code and severity for a core finding (Findings::emit)
  severities = {{{severities}}};  // the severities the domains declare: (fails, kept apart) (DS-963)
{externals}{carry}}}

void Store::load(drift::dd::store::Ojson doc) {{
  read(std::move(doc));
  free_checks();
  resolve();
}}

void Store::read(drift::dd::store::Ojson doc) {{
  const int first = static_cast<int>(instances.size());
{reopen_before}{reserve}  for (auto& j : all) take(j);
{reopen_after}}}

int Store::take(drift::dd::store::Ojson& j) {{
  Instance made;
  const std::string kind = j.value("kind", "");
  made.name = j.value("name", "");
  made.domain = kind.substr(0, kind.find(':'));
  if (const auto l = j.find("location"); l != j.end()) {{
    made.file = l->value("file", "");
    made.line = l->value("line", 0L);
    made.located = true;
  }}
  if (const auto r = j.find("ref_locations"); r != j.end() && r->is_object())  // where each ref writes each target (DS-1048)
    for (const auto& [ref, at] : r->items())
      if (at.is_object())
        for (const auto& [t, l] : at.items())
          if (l.is_object()) made.wroteAt[ref][t] = {{l.value("file", ""), l.value("line", 0L)}};
  if (const auto h = j.find("history"); h != j.end() && h->is_array()) made.history.assign(h->begin(), h->end());
  made.kind = kind_id(kind);
  const int id = static_cast<int>(instances.size());
  instances.push_back(std::move(made));
  const Instance& in = instances.back();
  byName[in.qname()].push_back(id);
  switch (in.kind) {{
{dispatch}
    default: foreign.emplace(id, kind);
  }}
{self.language.capture()}  return id;
}}

void Store::free_checks() {{
  for (int id = 0; id < static_cast<int>(instances.size()); ++id) {{
    switch (at(id).kind) {{
{free_dispatch}
      default: {{  // a kind of a domain not loaded is an external dependency, listed in not_read (DS-1004, the Owner's rule 3)
        const auto kind = foreign.find(id);
        if (kind != foreign.end() && !external(kind->second))
          report("E-KIND-UNKNOWN", "error", id, at(id).name + " is of kind " + kind->second + ", which no loaded domain declares");
      }}
    }}
  }}
  for (const drift::dd::store::Reopened& r : reopened) report("W-ATTR-REOPENED", "warning", r.id, r.message);
}}

void Store::resolve() {{
{index}  for (int id = 0; id < static_cast<int>(instances.size()); ++id) {{
    switch (at(id).kind) {{
{resolve}
      default: break;
    }}
  }}
{settle}
{"  hold();  // the held values, once the refs are resolved (DS-962)" if self.held.attributes() else ""}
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
{"  rule_language();  // the rules and definitions the document writes, after the domain's own (DS-960)" if self.language.any() else ""}
{calls}
}}

{chr(10).join(self.members.helpers)}

{members}
{edits}
}}  // namespace dd_generated
"""
