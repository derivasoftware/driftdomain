"""DsWalk: the one walk of a generated class of checks, its run(): the sets its checks read made once, then each entity
to the checks of its kind (DS-968, DS-1030, DS-1032, DS-1049, DS-1051)."""
from __future__ import annotations

import json

from driftdomain.ir.dscycles import DsCycles
from driftdomain.ir.names import Names


class DsWalk:
    """A generated class's run(), from what its checks are: (member, the sets it reads, the kinds it is asked of)."""

    FINDING = "std::vector<drift::core::finding::Finding>& out"

    def __init__(self, name: str):
        self.name: str = name  # the generated class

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
        # a class whose checks are all cycle walks asks nothing per entity: no loop, rather than one with an empty
        # switch (DS-1103)
        loop = (f"  for (const auto& entry : model.entities()) {{\n    const model::Entity& e = entry.second;\n"
                f"    if (e.expected) continue;\n    switch (e.kind) {{\n{cases}      default:\n        break;\n    }}\n  }}\n"
                if cases else "")
        return (f"void {self.name}::run(const Context& context, {self.FINDING}) {{\n  const model::Model& model = context.model();\n"
                f"{index}{made}{loop}}}\n")

    def every(self, made: list) -> dict:
        """Every set the checks read, each name once: name -> (how it is made, what it is made of)."""
        every: dict = {}
        for _, sets_of, _ in made:
            for n, v in sets_of.items():
                if every.setdefault(n, v) != v:
                    raise ValueError(f"two checks of {self.name} read {n} as two different sets")
        return every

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
