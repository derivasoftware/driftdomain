"""The design of the Python package the Python generator writes, in DriftSpec, written from the domain's IR apart from
the code (DS-1215): a host's E-DRIFT then compares two outputs of one IR. It shares only the generator's naming
(PyNames) and typing (PyTypes), which the goldens hold."""
from __future__ import annotations

from driftdomain.ir.model import Kind, Model, Ref
from driftdomain.ir.pynames import PyNames
from driftdomain.ir.pytypes import PyTypes


class PyIRDesign:
    """A domain's package as a DriftSpec module, from the IR by REQ-01685-1's rules: a module per domain module, each
    enum with its members, each kind's class under its parent's with its attributes, the ids of its refs, the properties
    that follow them and the inverses that name it. The runtime's two classes have the design their code is held to."""

    ROOT = "DomainEntity"
    RUNTIME = [
        ("class DomainEntity : BaseModel", ["+ dd_kind: ClassVar[str]", "+ dd_abstract: ClassVar[bool]", "+ id: str",
                                            "+ name: str", "- _index: Any", "+ model_post_init(context: Any) -> None"]),
        ("class Index", ["+ __init__(entities: Iterable[DomainEntity])", "+ static of(entity: DomainEntity) -> Index",
                         "+ get(id: str) -> DomainEntity | None", "+ one(id: str | None) -> Any",
                         "+ many(ids: Iterable[str]) -> tuple[Any, ...]",
                         "+ sources(entity: DomainEntity, keys: tuple[str, ...]) -> tuple[Any, ...]",
                         "+ entities: dict[str, DomainEntity]", "+ referring: dict[tuple[str, str], list[DomainEntity]]",
                         "+ open: set[str]"]),
    ]

    def __init__(self, model: Model, package: str, module: str, requirements: list[str], header: str):
        self.model: Model = model
        self.package: str = package
        self.module: str = module
        self.requirements: list[str] = requirements
        self.header: str = header
        self.names: dict[str, str] = PyNames.classes(model.order)

    def text(self) -> str:
        """The design file: the header as a comment, the package, the generated module and its modules by name."""
        tags = "".join(f"    @requirement {r}\n" for r in self.requirements)
        modules = {"_runtime": self.block(self.RUNTIME), "_enums": self.enums()}
        for k in self.model.order:
            modules[self.module_of(k)] = modules.get(self.module_of(k), "") + self.kind(k)
        body = "".join(f"    module {name} {{\n{text}    }}\n" for name, text in sorted(modules.items()))
        return (f"// {self.header.removeprefix('# ').rstrip()}\n\npackage {self.package} {{\n"
                f"  module {self.module} {{\n{tags}{body}  }}\n}}\n")

    def block(self, classes: list[tuple[str, list[str]]]) -> str:
        """Classes as DriftSpec writes them, each naming the requirements."""
        tags = "".join(f"        @requirement {r}\n" for r in self.requirements)
        return "".join(f"      {head} {{\n{tags}" + "".join(f"        {m}\n" for m in members) + "      }\n"
                       for head, members in classes)

    def enums(self) -> str:
        """Each enum with its members, by its Python name."""
        return self.block([(f"enum {e.type_name}", [", ".join(PyNames.field(v).upper() for v in e.values)])
                           for _, e in sorted(self.model.enums.items())])

    @staticmethod
    def module_of(k: Kind) -> str:
        """The kind's domain module as a Python module: its name but the last word, dots as underscores."""
        return PyNames.field(".".join(k.name.split(".")[:-1]).replace(".", "_") or k.domain)

    def kind(self, k: Kind) -> str:
        """The kind's class: its base, class variables, own attributes, ids and properties of its own refs, inverses."""
        base = self.names[k.parent] if k.parent else self.ROOT
        members = ["+ dd_kind: ClassVar[str]", "+ dd_abstract: ClassVar[bool]"]
        members += [f"+ {PyNames.field(a.name)}: {PyTypes.annotation(a)}" for a in self.attributes(k)]
        refs = self.refs(k)
        members += [f"+ {self.ids(r)}: {'str | None' if r.max == 1 else 'tuple[str, ...]'}" for r in refs]
        members += [f"+ {self.follows(k, r)}() -> {self.typed(r)}   // property" for r in refs]
        members += [f"+ {name}() -> tuple[{owners}, ...]   // property" for name, owners in self.inverses(k)]
        return self.block([(f"class {self.names[k.qname]} : {base}", members)])

    def attributes(self, k: Kind) -> list:
        """Its own attributes the root and its bases do not have."""
        had = {a.name for b in self.model.chain(k)[:-1] for a in b.own_attributes} | {"id", "name"}
        return [a for a in k.own_attributes if a.name not in had]

    def refs(self, k: Kind) -> list[Ref]:
        """Its own refs its bases do not declare."""
        had = {r.name for b in self.model.chain(k)[:-1] for r in b.own_refs}
        return [r for r in k.own_refs if r.name not in had]

    @staticmethod
    def ids(r: Ref) -> str:
        """The field of a ref's ids: <name>_id for a ref of one, <name>_ids for the rest."""
        return PyNames.field(r.name.replace("-", "_").replace(".", "_") + ("_id" if r.max == 1 else "_ids"))

    def follows(self, k: Kind, r: Ref) -> str:
        """The property following a ref: its name, or <name>_ref when one of the kind's attributes has the name."""
        plain = r.name.replace("-", "_").replace(".", "_")
        return f"{plain}_ref" if r.name in {a.name for a in self.model.attributes(k)} else PyNames.field(r.name)

    def typed(self, r: Ref) -> str:
        """What a ref's property gives: its target's class (any kind is the root), one or None, or a tuple."""
        what = self.ROOT if r.target == "*" else " | ".join(self.names[t] for t in r.target.split("|"))
        return f"{what} | None" if r.max == 1 else f"tuple[{what}, ...]"

    def inverses(self, k: Kind) -> list[tuple[str, str]]:
        """Each inverse a ref targeting the kind itself declares, with the classes of every ref of that inverse that
        targets the kind or a base."""
        chain = {c.qname for c in self.model.chain(k)}
        found: dict[str, list[Ref]] = {}
        for other in self.model.order:
            for r in other.own_refs:
                if r.inverse and r.target != "*" and chain & set(r.target.split("|")):
                    found.setdefault(PyNames.field(r.inverse), []).append(r)
        return [(name, " | ".join(dict.fromkeys(self.names[r.owner] for r in refs))) for name, refs in found.items()
                if any(k.qname in r.target.split("|") for r in refs)]
