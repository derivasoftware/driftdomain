"""The generated store's members its C layer edits it through (DS-1363)."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.kind import Kind
from driftdomain.ir.loaders import Loaders
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names
from driftdomain.ir.ref import Ref


class Edits:
    """What drift::dd::store::Live asks of a store: a field of an instance by its number in the key table (Field: the
    struct's own member, the type and the parse function load reads it with), a ref's relation, the instance a written
    name names for a ref, an inverse's sources, and the instances put back as nothing was resolved. A member is found
    by the kind that declares it, so a descendant's is its base's."""

    DECLS = """  // What the C layer edits the store through (DS-1363); a name is its number in the key table.
  static std::string_view key_name(int key);
  static std::string_view inverse_name(int inverse);
  static const std::vector<drift::dd::store::KindRow>& kinds();
  /// The kind's attribute of that name on the instance; none when its kind declares none.
  drift::dd::store::Field field(int id, int key);
  /// The attributes held down the containment tree (DS-962).
  static const std::vector<int>& held_keys();
  /// The kind's ref of that name, or nullptr.
  drift::dd::store::Relation* relation(int id, int key);
  std::vector<drift::dd::store::Relation*> relations();
  /// The instance `t` names when the ref writes it, as resolve relates it: -1 for none, -2 for one of a kind it does not take.
  int target(int id, int key, const std::string& t);
  /// The instances whose refs of that inverse name this one, sorted; false when its kind has no such inverse.
  bool sources(int id, int inverse, std::vector<int>& out);
  /// The instance's typed value as a new one's, and nothing kept as it was written.
  void empty(int id);
  /// Only the first `count` instances kept.
  void shorten(std::size_t count);
  /// The store as before its names were resolved: no finding, no relation.
  void forget();
  void note_attribute(int id, const std::string& name, const drift::dd::store::Ojson* value);
  void note_ref(int id, const std::string& name, bool written);
  /// An instance that stands for a deleted one, so those after it keep their ids (DS-1373).
  void gap();
  /// What the store keeps of an instance as its document wrote it, put in `out`.
  void as_written(int id, drift::dd::store::Ojson& out) const;
"""

    def __init__(self, loaders: Loaders, language: bool):
        self.loaders: Loaders = loaders
        self.model: Model = loaders.x.model
        self.language: bool = language  # the store keeps what an instance writes for the rule language too (DS-960)

    @staticmethod
    def inverses(model: Model) -> dict[str, list[Ref]]:
        """Each inverse's name, in name order -> the refs that have it: its number is its place."""
        out: dict[str, list[Ref]] = {}
        for k in model.order:
            for r in k.own_refs:
                if r.inverse:
                    out.setdefault(r.inverse, []).append(r)
        return dict(sorted(out.items()))

    def code(self) -> tuple[str, str]:
        """The members' bodies and their declarations."""
        bodies = [self.names("key_name", "key", list(self.model.keys)),
                  self.names("inverse_name", "inverse", list(self.inverses(self.model))), self.kinds(), self.field(),
                  self.held_keys(), self.relation(), self.target(), self.sources(), self.empty(), self.forget(), self.notes(), self.imaged()]
        return "\n\n".join(bodies) + "\n", self.DECLS

    @staticmethod
    def names(member: str, of: str, names: list[str]) -> str:
        """A table of names by their number; empty for a number that is none's."""
        listed = ", ".join(json.dumps(n) for n in names)
        return (f"std::string_view Store::{member}(int {of}) {{\n"
                f"  static constexpr std::array<std::string_view, {len(names)}> kNames{{{{{listed}}}}};\n"
                f"  return {of} >= 0 && {of} < static_cast<int>(kNames.size()) ? kNames[static_cast<std::size_t>({of})] : std::string_view();\n}}")

    def kinds(self) -> str:
        """Each kind by its id: its qualified name, its parent's id, whether it is abstract."""
        rows = "\n".join(f"    {{{json.dumps(k.qname)}, {self.model.position(self.model.kinds[k.parent]) if k.parent in self.model.kinds else -1}, "
                         f"{'true' if k.abstract else 'false'}}}," for k in self.model.order)
        return (f"const std::vector<drift::dd::store::KindRow>& Store::kinds() {{\n  static const std::vector<drift::dd::store::KindRow> kKinds{{\n"
                f"{rows}\n  }};\n  return kKinds;\n}}")

    def by_name(self, members: str, line) -> str:
        """The cases of a switch on a name's number: a line per kind that declares it, the root's first."""
        cases: dict[int, list[str]] = {}
        for k in self.model.order:
            for m in getattr(k, members):
                cases.setdefault(self.model.key(m.name), []).append(line(k, m))
        return "\n".join(f"    case {key}:  // {list(self.model.keys)[key]}\n" + "\n".join(lines) + "\n      break;"
                         for key, lines in sorted(cases.items()))

    def field(self) -> str:
        """field(): the member, its type, the value a new instance has for it."""
        return ("drift::dd::store::Field Store::field(int id, int key) {\n  static_cast<void>(id);\n  switch (key) {\n"
                + self.by_name("own_attributes", self.field_line) + "\n    default: break;\n  }\n  return {};\n}")

    def field_line(self, k: Kind, a: Attribute) -> str:
        """One attribute's: found when the instance is of the kind that declares it or of one derived from it."""
        value = CppTypes.value(a)
        member = f"std::optional<{value}>" if a.optional and not a.has_default else value
        of = a.enum or a.element_enum
        words = "{" + ", ".join(json.dumps(v) for v in of.values) + "}" if of else "{}"
        name = Names.member(a.name)
        return (f"      if (const {k.cpp}* o = as_{k.id[2:]}(id)) {{\n        static const {k.cpp} kNew{{}};\n"
                f"        static const drift::dd::store::FieldOf<{member}, {value}, {self.loaders.parsers.parser(a)}> kType({json.dumps(a.type_text)}, {words});\n"
                f"        return {{&kType, &const_cast<{k.cpp}*>(o)->{name}, &kNew.{name}, {'true' if a.has_default else 'false'}, "
                f"{'true' if a.held else 'false'}}};\n      }}")

    def held_keys(self) -> str:
        """held_keys(): each held attribute's number."""
        keys = sorted({self.model.key(a.name) for k in self.model.order for a in k.own_attributes if a.held})
        return ("const std::vector<int>& Store::held_keys() {\n  static const std::vector<int> kHeld{"
                + ", ".join(str(k) for k in keys) + "};\n  return kHeld;\n}")

    def relation(self) -> str:
        """relation() and relations(): a ref's table, and every one."""
        cases = self.by_name("own_refs", lambda k, r: f"      if (as_{k.id[2:]}(id)) return &{r.table};")
        every = ", ".join(f"&{r.table}" for k in self.model.order for r in k.own_refs)
        return ("drift::dd::store::Relation* Store::relation(int id, int key) {\n  static_cast<void>(id);\n  switch (key) {\n"
                f"{cases}\n    default: break;\n  }}\n  return nullptr;\n}}\n\n"
                f"std::vector<drift::dd::store::Relation*> Store::relations() {{ return {{{every}}}; }}")

    def target(self) -> str:
        """target(): a written name resolved as resolve does, saying nothing."""
        return ("int Store::target(int id, int key, const std::string& t) {\n  static_cast<void>(id);\n  static_cast<void>(t);\n  switch (key) {\n"
                + self.by_name("own_refs", self.target_line) + "\n    default: break;\n  }\n  return -1;\n}")

    def target_line(self, k: Kind, r: Ref) -> str:
        """One ref's: a pinned name reads as the latest of its base, as W-REVISION-DRIFT relates it (DS-961)."""
        pinned = ""
        split = self.loaders.revision_split(r)
        if split:
            cut, unpinned, domains = split
            pinned = (f"    {{\n{cut}      if (cut == std::string::npos && ({unpinned})) return -1;\n"
                      f"      const int to = cut == std::string::npos ? -1 : revisions.latest(t.substr(0, cut), {domains});\n"
                      f"      if (to >= 0 && ({self.loaders.accepts(r)})) return to;\n    }}\n")
        return (f"      if (as_{k.id[2:]}(id)) {{\n{pinned}{self.loaders.resolve_lines(r)}"
                f"        return to < 0 ? -1 : (({self.loaders.accepts(r)}) ? to : -2);\n      }}")

    def sources(self) -> str:
        """sources(): an inverse's instances, on a kind one of its refs names."""
        cases = []
        for i, (name, refs) in enumerate(self.inverses(self.model).items()):
            kinds = sorted({self.model.position(c) for r in refs for c in self.model.concrete(r.target)})
            if not kinds:
                continue
            tables = ", ".join(f"&{r.table}" for r in refs)
            cases.append(f"    case {i}:  // {name}\n      switch (at(id).kind) {{\n"
                         + "\n".join(f"        case {k}:" for k in kinds)
                         + f"\n          out = drift::dd::store::Relation::sources_of({{{tables}}}, id);\n          return true;\n"
                           "        default: return false;\n      }")
        return ("bool Store::sources(int id, int inverse, std::vector<int>& out) {\n  static_cast<void>(id);\n  static_cast<void>(out);\n"
                "  switch (inverse) {\n" + "\n".join(cases) + "\n    default: return false;\n  }\n}")

    def empty(self) -> str:
        """empty(): a deleted instance's value gives back what it held; shorten(): the instances a failed call added."""
        members = self.loaders.x.members
        cases = "\n".join(f"    case {self.model.position(k)}: {members.table(k)}[at(id).index] = {{}}; break;"
                          for k in self.model.order if not k.abstract)
        written, fewer = "", ""
        if self.language:
            written = ("  rule_written[static_cast<std::size_t>(id)] = drift::dd::store::Ojson::object();\n"
                       "  rule_refs[static_cast<std::size_t>(id)].clear();\n  rule_clauses.erase(static_cast<std::size_t>(id));\n")
            fewer = ("  if (rule_written.size() > count) rule_written.resize(count);\n  if (rule_refs.size() > count) rule_refs.resize(count);\n"
                     "  rule_clauses.erase(rule_clauses.lower_bound(count), rule_clauses.end());\n")
        return (f"void Store::empty(int id) {{\n  switch (at(id).kind) {{\n{cases}\n    default: break;\n  }}\n{written}}}\n\n"
                f"void Store::shorten(std::size_t count) {{\n  instances.resize(count);\n{fewer}}}")

    def forget(self) -> str:
        """forget(): everything resolve and the checks make again."""
        externals = "".join(f"  unread({json.dumps(d)});\n" for d in self.model.externals)
        return ("void Store::forget() {\n  findings.clear();\n  notRead.clear();\n  check_times.clear();\n  open.clear();\n"
                f"{externals}  for (drift::dd::store::Relation* r : relations()) r->clear();\n}}")

    def notes(self) -> str:
        """What an instance writes, kept as written for the rule language when a document can write a rule."""
        if not self.language:
            return ("void Store::note_attribute(int, const std::string&, const drift::dd::store::Ojson*) {}\n\n"
                    "void Store::note_ref(int, const std::string&, bool) {}")
        return """void Store::note_attribute(int id, const std::string& name, const drift::dd::store::Ojson* value) {
  drift::dd::store::Ojson& kept = rule_written[static_cast<std::size_t>(id)];
  if (value) kept[name] = *value;
  else kept.erase(name);
  rule_clauses.erase(static_cast<std::size_t>(id));  // its clause lines are where they were written, not here
}

void Store::note_ref(int id, const std::string& name, bool written) {
  std::vector<std::string>& kept = rule_refs[static_cast<std::size_t>(id)];
  const auto held = std::find(kept.begin(), kept.end(), name);
  if (written && held == kept.end()) kept.push_back(name);
  if (!written && held != kept.end()) kept.erase(held);
}"""

    def imaged(self) -> str:
        """What an image of the store asks of it beyond its fields (DS-1373): a deleted instance's place, and what is kept
        for the rule language, which an instance's typed value does not say."""
        gap = "void Store::gap() {\n  instances.emplace_back();\n  instances.back().erased = true;\n"
        if not self.language:
            return gap + "}\n\nvoid Store::as_written(int, drift::dd::store::Ojson&) const {}"
        return gap + """  rule_written.push_back(drift::dd::store::Ojson::object());
  rule_refs.emplace_back();
}

void Store::as_written(int id, drift::dd::store::Ojson& out) const {
  const auto at = static_cast<std::size_t>(id);
  out["attributes"] = rule_written[at];
  for (const std::string& ref : rule_refs[at]) out["refs"][ref] = drift::dd::store::Ojson::array();
  if (const auto clauses = rule_clauses.find(at); clauses != rule_clauses.end()) out["clauses"] = clauses->second;
}"""
