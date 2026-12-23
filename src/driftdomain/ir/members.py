"""The generated store's names and the member functions written once, as an expression first needs them."""
from __future__ import annotations

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.cpp_types import CppTypes
from driftdomain.ir.kind import Kind
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names


class Members:
    """Each kind's table and id, and the store's member functions: each declared and defined once, in the order
    first asked for."""

    def __init__(self, model: Model):
        self.model: Model = model
        self.helpers: list[str] = []  # generated member functions (bodies)
        self.decls: list[str] = []  # their declarations
        self.declared: set[str] = set()  # the same, to look a declaration up at once (DS-1276)

    def table(self, k: Kind) -> str:
        """The store member that holds the kind's typed instances."""
        return "t_" + k.id[2:]

    def kind_index(self, k: Kind) -> int:
        """The kind's id in the generated store: its place in the model's order."""
        return self.model.position(k)

    def add(self, name: str, body: str, decl: str) -> str:
        """A member function, kept once by its declaration; its name."""
        if decl not in self.declared:
            self.declared.add(decl)
            self.decls.append(decl)
            self.helpers.append(body)
        return name

    def accessor(self, k: Kind) -> tuple[str, str, str]:
        """as_<k>(id): the instance as its kind's struct (a descendant seen through its base): name, body, decl."""
        name = f"as_{k.id[2:]}"
        cases = "\n".join(f"    case {self.kind_index(c)}: return &{self.table(c)}[at(id).index];"
                          for c in self.model.concrete(k.qname))
        return name, (f"const {k.cpp}* Store::{name}(int id) const {{\n  switch (at(id).kind) {{\n{cases}\n"
                      f"    default: return nullptr;\n  }}\n}}"), f"const {k.cpp}* {name}(int id) const;"

    def getter(self, k: Kind, a: Attribute) -> str:
        """get_<k>_<a>(id), added: the attribute's value, or Skip when it has none."""
        name = f"get_{k.id[2:]}_{Names.ident(a.name)}"
        acc = f"as_{k.id[2:]}"
        unwrap = "*o->" if (a.optional and not a.has_default) else "o->"
        vt = CppTypes.value(a)
        # by const reference: the value lives in its kind's table, which nothing changes while the checks run
        body = (f"const {vt}& Store::{name}(int id) const {{\n  if (!at(id).present.count({self.model.key(a.name)} /* {a.name} */)) "
                f"throw drift::dd::store::Skip{{}};\n  const auto* o = {acc}(id);\n  return {unwrap}{Names.member(a.name)};\n}}")
        return self.add(name, body, f"const {vt}& {name}(int id) const;")
