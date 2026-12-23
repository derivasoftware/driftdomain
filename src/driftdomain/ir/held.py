"""The generated store's held values (DS-962): the engine's HeldValues, as C++ over the store's typed tables."""
from __future__ import annotations

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.kind import Kind
from driftdomain.ir.members import Members
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names


class Held:
    """hold(): after the refs are resolved, every instance that writes no value of a held attribute takes the one its
    nearest container writes, up the refs whose base is contains (holder to held), as the engine does: the holder is
    the first loaded (the lowest id) when several hold it; only a container whose kind declares the attribute with the
    same name and type gives its value, any other is passed through; a cycle above, or nothing written above, leaves
    it as it is. The value goes into the typed field and its key into `present`, never into `keys`, so written() stays
    true only of what an instance writes itself. One walk per held attribute, each instance settled once."""

    def __init__(self, model: Model, members: Members):
        self.model: Model = model
        self.members: Members = members

    def attributes(self) -> list[Attribute]:
        """Each held attribute once, by name, in the model's order (the Model refuses one name held with two types)."""
        out: dict[str, Attribute] = {}
        for k in self.model.order:
            for a in self.model.attributes(k):
                if a.held and a.name not in out:
                    out[a.name] = a
        return list(out.values())

    def declaring(self, held: Attribute) -> list[tuple[Kind, Attribute]]:
        """Every kind whose instances can give the value: it declares the attribute with the same name and type."""
        out = []
        for k in self.model.order:
            for a in self.model.attributes(k):
                if a.name == held.name and a.type == held.type:
                    out.append((k, a))
                    break
        return out

    def holding(self, held: Attribute) -> list[Kind]:
        """Every kind whose instances take the value: it declares the attribute held."""
        return [k for k, a in self.declaring(held) if a.held]

    def code(self) -> tuple[list[str], list[str]]:
        """The members' bodies and declarations; none when no attribute is held."""
        attrs = self.attributes()
        if not attrs:
            return [], []
        tables = [r.table for k in self.model.order for r in k.own_refs if r.base == "contains"]
        holders = "\n".join(f"  for (const auto& [from, to] : {t}.rows) if (container[to] < 0 || from < container[to]) container[to] = from;"
                            for t in tables)
        calls = "\n".join(f"  hold_{Names.ident(a.name)}(container);" for a in attrs)
        bodies = [f"""void Store::hold() {{
  // each instance's holder through a contains ref, the first loaded when several hold it
  std::vector<int> container(instances.size(), -1);
{holders}
{calls}
}}"""]
        decls = ["void hold();"]
        for a in attrs:
            b, d = self.attribute(a)
            bodies.append(b)
            decls.append(d)
        return bodies, decls

    def attribute(self, held: Attribute) -> tuple[str, str]:
        """hold_<a>(container): the walk for one held attribute."""
        ident, member = Names.ident(held.name), Names.member(held.name)
        key = f"{self.model.key(held.name)} /* {held.name} */"
        give = []
        for k, a in self.declaring(held):
            for c in self.model.concrete(k.qname):
                unwrap = "*" if (a.optional and not a.has_default) else ""
                field = f"{self.members.table(c)}[at(id).index].{member}"
                give.append(f"      case {self.members.kind_index(c)}: return &{unwrap}{field};")
        take = []
        for k in self.holding(held):
            for c in self.model.concrete(k.qname):
                take.append(f"      case {self.members.kind_index(c)}: {self.members.table(c)}[at(id).index].{member} = v; break;")
        vt = CppTypes.value(held)
        give_cases = "\n".join(sorted(set(give), key=give.index))
        take_cases = "\n".join(sorted(set(take), key=take.index))
        body = f"""void Store::hold_{ident}(const std::vector<int>& container) {{
  // the value an instance writes itself, well typed, when its kind declares it with this name and type; else nullptr
  const auto written = [&](int id) -> const {vt}* {{
    if (!at(id).keys.count({key}) || !at(id).present.count({key})) return nullptr;
    switch (at(id).kind) {{
{give_cases}
      default: return nullptr;
    }}
  }};
  const auto set = [&](int id, const {vt}& v) {{
    switch (at(id).kind) {{
{take_cases}
      default: return;
    }}
    instances[static_cast<std::size_t>(id)].present.insert({key});
  }};
  constexpr int kUnsettled = -2, kAsking = -3;
  std::vector<int> settled(instances.size(), kUnsettled);
  std::vector<int> path;
  for (int id = 0; id < static_cast<int>(instances.size()); ++id) {{
    if (written(id)) continue;
    switch (at(id).kind) {{
{chr(10).join(sorted({f"      case {self.members.kind_index(c)}:" for k in self.holding(held) for c in self.model.concrete(k.qname)}))}
        break;
      default: continue;
    }}
    path.clear();
    int found = -1;
    for (int up = id; up >= 0;) {{
      const int known = settled[static_cast<std::size_t>(up)];
      if (known == kAsking) break;  // a cycle: nothing written above it holds
      if (known != kUnsettled) {{ found = known; break; }}
      if (written(up)) {{ found = up; settled[static_cast<std::size_t>(up)] = up; break; }}
      settled[static_cast<std::size_t>(up)] = kAsking;
      path.push_back(up);
      up = container[static_cast<std::size_t>(up)];
    }}
    for (const int p : path) settled[static_cast<std::size_t>(p)] = found;
    if (found >= 0) set(id, *written(found));
  }}
}}"""
        return body, f"void hold_{ident}(const std::vector<int>& container);"
