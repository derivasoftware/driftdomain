"""A domain's kinds as one Python module of Pydantic models (DS-1170, DS-1194): python -m driftdomain.ir.pygenerator."""
from __future__ import annotations

import argparse
import json
import re
import sys
import textwrap
from pathlib import Path

from driftdomain.ir.generator import Generator
from driftdomain.ir.kind import Kind
from driftdomain.ir.model import Model
from driftdomain.ir.pyirdesign import PyIRDesign
from driftdomain.ir.pynames import PyNames
from driftdomain.ir.pytypes import PyTypes
from driftdomain.ir.ref import Ref


class PyGenerator:
    """One Python module from a domain's dd-ir/0: each enum a text-valued enum, each kind a frozen Pydantic model whose
    base is its parent's class, its attributes typed fields, its refs the ids they name with a property that gives
    their typed targets, each inverse a property that gives the sources, and the tables a host fills it by."""

    TOOL = "python -m driftdomain.ir.pygenerator"
    ROOT = "DomainEntity"
    # the parts every generated module has whatever its domain: the root and the index that binds a model's entities,
    # which the properties read through
    RUNTIME = '''

class DomainEntity(_pd.BaseModel):
    """An entity of the domain: its id, its name, and the kind it is of, by its qualified name (REQ-01680-1)."""

    # each kind's validator is built on its first use, not at import: a host typing a model pays only for the kinds
    # it holds (DS-1238)
    model_config = _pd.ConfigDict(frozen=True, populate_by_name=True, defer_build=True)
    dd_kind: ClassVar[str] = ""
    dd_abstract: ClassVar[bool] = True
    id: str
    name: str = ""
    _index: Any = _pd.PrivateAttr(default=None)

    def model_post_init(self, context: Any, /) -> None:
        if type(self).dd_abstract:
            raise TypeError(f"{type(self).__name__} is abstract: an entity is of a kind derived from it")

    @classmethod
    def __pydantic_init_subclass__(cls, **kwargs: Any) -> None:
        """Pydantic wraps the model_post_init a class inherits again at every level of a hierarchy with private
        attributes, so an entity set its private state once per level (DS-1241). A class whose wrapper only wraps its
        parent's takes its parent's: one wrapper, whatever the depth; a class's own model_post_init stays wrapped."""
        super().__pydantic_init_subclass__(**kwargs)
        wrapper = cls.__dict__.get("model_post_init")
        inner = getattr(wrapper, "__wrapped__", None)
        if inner is not None and getattr(inner, "__code__", None) is wrapper.__code__:
            cls.model_post_init = inner

    def __eq__(self, other: object) -> bool:
        """Equal by kind and fields: the Index an entity is bound to is not part of what it is."""
        return type(self) is type(other) and self.__dict__ == other.__dict__

    def __hash__(self) -> int:
        """By kind and id, which equal entities share: a map field holds a dict, which has no hash."""
        return hash((type(self), self.id))


class Index:
    """The entities of one model by their ids, each bound to it, so a ref's property gives its typed targets and an
    inverse's property the entities whose ref names it. An id a ref names that the model has none of is open: its
    property gives None for a ref of one and leaves it out of a ref of many, and open lists it."""

    def __init__(self, entities: Iterable[DomainEntity]):
        self.entities: dict[str, DomainEntity] = {e.id: e for e in entities}
        for e in self.entities.values():
            e._index = self

    @functools.cached_property
    def referring(self) -> dict[tuple[str, str], list[DomainEntity]]:
        """The entities whose ref of a key names a target, by (key, target), in the entities' order: built on its
        first use, so a host that follows no inverse never builds it (DS-1242)."""
        referring: dict[tuple[str, str], list[DomainEntity]] = {}
        for e in self.entities.values():
            for key, field in REFS.get(type(e).dd_kind, ()):
                value = getattr(e, field)
                for target in (value,) if isinstance(value, str) else value or ():
                    referring.setdefault((key, target), []).append(e)
        return referring

    @functools.cached_property
    def open(self) -> set[str]:
        """The ids a ref names that the model has none of."""
        return {target for _key, target in self.referring if target not in self.entities}

    @staticmethod
    def of(entity: DomainEntity) -> Index:
        """The Index the entity is bound to; LookupError when it is in none."""
        if entity._index is None:
            raise LookupError(f"{entity.id} is in no Index: build one over its model to follow its refs")
        return entity._index

    def get(self, id: str) -> DomainEntity | None:
        """The entity of the id, or None when the model has none."""
        return self.entities.get(id)

    def one(self, id: str | None) -> Any:
        """The entity a ref of one names, or None when it names none or an open id."""
        return None if id is None else self.entities.get(id)

    def many(self, ids: Iterable[str]) -> tuple[Any, ...]:
        """The entities a ref of many names, in its order, its open ids left out."""
        return tuple(self.entities[i] for i in ids if i in self.entities)

    def sources(self, entity: DomainEntity, keys: tuple[str, ...]) -> tuple[Any, ...]:
        """The entities whose refs of the keys name the entity."""
        return tuple(e for key in keys for e in self.referring.get((key, entity.id), ()))
'''

    def __init__(self, model: Model, source: str, revision: str | None = None):
        self.model: Model = model
        self.source: str = Generator.relative(source)
        self.revision: str | None = revision
        self.names: dict[str, str] = PyNames.classes(model.order)
        self.meanings: dict[str, dict] = {f"{d['name']}:{e['name']}": e for d in model.doc["domains"] for e in d["entities"]}
        self.refuse_clashes()

    def refuse_clashes(self) -> None:
        """Two top-level names alike (a kind's class, an enum's, the runtime's) would hide one another: refused."""
        seen: dict[str, str] = {n: "the runtime" for n in (self.ROOT, "Index", "KINDS", "REFS")}
        named = [(n, f"kind {q}") for q, n in self.names.items()]
        named += [(e.type_name, f"enum {d}:{e.name}") for (d, _), e in sorted(self.model.enums.items())]
        for name, what in named:
            if name in seen and seen[name] != what:
                raise ValueError(f"{what} and {seen[name]} are both {name} in Python")
            seen[name] = what

    def header(self) -> str:
        """The line the module opens with: what made it, from what, and that it is regenerated, not edited."""
        at = f" at {self.revision}" if self.revision else ""
        return f"# Generated by driftdomain {Generator.version()} ({self.TOOL}) from {self.source}{at}. Do not edit: regenerate.\n"

    def module_of(self, k: Kind) -> str:
        """The Python module a kind's class is written in: its domain module, dots as underscores (structure.members.method
        is in structure_members), or the domain's name for a kind written in none."""
        path = k.name.rsplit(".", 1)[0] if "." in k.name else k.domain
        return PyNames.field(path.replace(".", "_").replace("-", "_"))

    def modules(self) -> dict[str, list[Kind]]:
        """Each module's kinds, the modules in the order their first kind comes, bases first."""
        out: dict[str, list[Kind]] = {}
        paths: dict[str, str] = {}
        for k in self.model.order:
            m, path = self.module_of(k), k.name.rsplit(".", 1)[0] if "." in k.name else k.domain
            if m in ("_runtime", "_enums", "__init__") or paths.setdefault(m, path) != path:
                raise ValueError(f"the domain modules {paths.get(m, m)} and {path} are both the Python module {m}")
            out.setdefault(m, []).append(k)
        return out

    def files(self) -> dict[str, str]:
        """The package, by file: _runtime.py (the root, the Index and REFS), _enums.py, a module per domain module and an
        __init__.py that gives every name and KINDS."""
        modules = self.modules()
        self.refuse_cycles(modules)
        out = {"_runtime.py": self.runtime_file(), "_enums.py": self.enums_file()}
        out.update({f"{m}.py": self.module_file(m, kinds) for m, kinds in modules.items()})
        out["__init__.py"] = self.init_file(modules)
        return out

    def refuse_cycles(self, modules: dict[str, list[Kind]]) -> None:
        """A module importing another for a base that imports it back for one of its own would not import: refused."""
        needs = {m: {self.module_of(self.model.kinds[k.parent]) for k in kinds if k.parent} - {m}
                 for m, kinds in modules.items()}
        done: set[str] = set()

        def visit(m: str, path: tuple[str, ...]) -> None:
            if m in path:
                raise ValueError(f"the modules {' -> '.join(path[path.index(m):] + (m,))} take bases from one another")
            if m not in done:
                for n in sorted(needs[m]):
                    visit(n, path + (m,))
                done.add(m)

        for m in modules:
            visit(m, ())

    def opening(self, what: str) -> str:
        """A file's header, docstring and the future import."""
        domains = ", ".join(self.model.domains)
        return f'{self.header()}"""The {domains} domain\'s {what}, generated from its .dd files."""\n\nfrom __future__ import annotations\n'

    @staticmethod
    def import_line(module: str, names: list[str], indent: str = "") -> str:
        """from <module> import the names, wrapped one a line in brackets past 120 columns."""
        line = f"{indent}from {module} import {', '.join(names)}"
        if len(line) <= 120:
            return line + "\n"
        inner = "".join(f"{indent}    {n},\n" for n in names)
        return f"{indent}from {module} import (\n{inner}{indent})\n"

    def runtime_file(self) -> str:
        """The root, the Index and REFS: what every module reads through."""
        imports = "\nimport functools\nfrom typing import Any, ClassVar, Iterable\n\nimport pydantic as _pd\n"
        return self.opening("runtime: the root of its kinds, the Index and REFS") + imports + self.RUNTIME + self.tables_refs()

    def enums_file(self) -> str:
        """Each enum of the domain."""
        return self.opening("enums") + "\nfrom enum import Enum as _Enum\n" + self.enums()

    def module_file(self, module: str, kinds: list[Kind]) -> str:
        """The classes of a domain module, with what they take from the runtime, the enums and the other modules."""
        body = "".join(self.kind(k) for k in kinds)
        own = {self.names[k.qname] for k in kinds}
        words = set(re.findall(r"\b[A-Z]\w*\b", re.sub(r'"""[\s\S]*?"""', "", body)))  # docstrings name no class
        enums = sorted(e.type_name for e in self.model.enums.values() if e.type_name in words)
        bases = {self.names[k.parent] for k in kinds if k.parent} - own
        located = {self.names[k.qname]: self.module_of(k) for k in self.model.order}
        others = {n for n in words & set(located) if n not in own}
        runtime = sorted(n for n in (self.ROOT, "Index") if n in words)
        lines = ["from typing import " + ", ".join(sorted({"ClassVar"} | ({"TYPE_CHECKING"} if others - bases else set())))]
        text = "\n" + lines[0] + "\n"
        if "_pd." in body:
            text += "\nimport pydantic as _pd\n"
        text += "\n" + self.import_line("._runtime", runtime)
        if enums:
            text += self.import_line("._enums", enums)
        for m in dict.fromkeys(located[n] for n in sorted(bases, key=lambda n: located[n])):
            text += self.import_line(f".{m}", sorted(n for n in bases if located[n] == m))
        later = others - bases
        if later:
            text += "\nif TYPE_CHECKING:\n"
            for m in sorted({located[n] for n in later}):
                text += self.import_line(f".{m}", sorted(n for n in later if located[n] == m), "    ")
        return self.opening(f"{module} kinds as Pydantic models") + text + body

    def init_file(self, modules: dict[str, list[Kind]]) -> str:
        """Every name of the package, and KINDS: each kind's class by its qualified name."""
        text = "\n" + self.import_line("._runtime", ["REFS", self.ROOT, "Index"])
        enums = sorted(e.type_name for e in self.model.enums.values())
        if enums:
            text += self.import_line("._enums", enums)
        for m, kinds in modules.items():
            text += self.import_line(f".{m}", [self.names[k.qname] for k in kinds])
        every = ["KINDS", "REFS", self.ROOT, "Index"] + enums + [self.names[k.qname] for k in self.model.order]
        kinds_table = "".join(f"    {json.dumps(k.qname)}: {self.names[k.qname]},\n" for k in self.model.order)
        listed = "".join(f"    {json.dumps(n)},\n" for n in every)
        return (self.opening("kinds as Pydantic models") + text +
                f"\nKINDS: dict[str, type[{self.ROOT}]] = {{\n{kinds_table}}}\n\n__all__ = [\n{listed}]\n")

    def enums(self) -> str:
        """Each enum of the domain as a text-valued enum, its members as written."""
        out = []
        for (_, _), e in sorted(self.model.enums.items()):
            members = "".join(f"    {PyNames.field(v).upper()} = {json.dumps(v)}\n" for v in e.values)
            out.append(f"\n\nclass {e.type_name}(str, _Enum):\n    \"\"\"{e.domain}:{e.name}\"\"\"\n\n{members}")
        return "".join(out)

    def kind(self, k: Kind) -> str:
        """The kind's class: its parent's class as its base, its own attributes and refs as fields, the properties that
        follow its refs and the inverses that name it."""
        base = self.names[k.parent] if k.parent else self.ROOT
        meaning = self.meanings.get(k.qname, {}).get("meaning") or k.qname
        lines = [f"\n\nclass {self.names[k.qname]}({base}):", f"    {self.docstring(meaning)}", "",
                 f"    dd_kind: ClassVar[str] = {json.dumps(k.qname)}", f"    dd_abstract: ClassVar[bool] = {k.abstract}"]
        inherited, used = self.inherited(k), set()
        attributes = self.attribute_fields(k, inherited, used)  # first: an attribute keeps a name a ref shares with it
        fields, properties = self.ref_members(k, inherited, used)
        return "\n".join(lines + attributes + fields + properties + self.inverse_members(k, inherited, used)) + "\n"

    @staticmethod
    def claim(k: Kind, name: str, what: str, used: set[str]) -> None:
        """Takes a Python name for one of the kind's members: two members spelt alike would hide one another, refused."""
        if name in used:
            raise ValueError(f"{k.qname}: {what} and another of its members are both {name} in Python")
        used.add(name)

    def attribute_fields(self, k: Kind, inherited: set[str], used: set[str]) -> list[str]:
        """The fields of the kind's own attributes, but for the root's and those its bases have; used gains them."""
        out = []
        for a in k.own_attributes:
            name = PyNames.field(a.name)
            if a.name in ("id", "name") or name in self.base_attributes(k):
                continue  # the root's, or a base's attribute already
            if name in inherited:
                raise ValueError(f"{k.qname}: attribute {a.name} and a member of its bases are both {name} in Python")
            self.claim(k, name, f"attribute {a.name}", used)
            out.append(self.field(name, a.name, PyTypes.annotation(a), PyTypes.default(a)))
        return out

    def ref_members(self, k: Kind, inherited: set[str], used: set[str]) -> tuple[list[str], list[str]]:
        """The fields of ids of the kind's own refs and the properties that follow them, but for those its bases have;
        used gains their names."""
        fields, properties = [], []
        for r in k.own_refs:
            name, field = self.ref_names(r)
            if name in inherited and field in inherited:
                continue  # a base's ref already
            self.claim(k, name, f"ref {r.name}", used)
            self.claim(k, field, f"ref {r.name}'s ids", used)
            one = r.max == 1
            written = field if self.shadowed(r) else r.name  # the attribute holds the .dd name as its alias
            fields.append(self.field(field, written, "str | None" if one else "tuple[str, ...]", "None" if one else "()"))
            properties.append(self.forward(r, name, field))
        return fields, properties

    def inverse_members(self, k: Kind, inherited: set[str], used: set[str]) -> list[str]:
        """The properties of the inverses whose refs name the kind itself: those naming only a base are the base's."""
        out = []
        for name, refs in self.inverses(k).items():
            if any(k.qname in r.target.split("|") for r in refs):
                if name in inherited:
                    raise ValueError(f"{k.qname}: inverse {refs[0].inverse} and a member of its bases are both {name} "
                                     "in Python")
                self.claim(k, name, f"inverse {refs[0].inverse}", used)
                out.append(self.inverse(refs, name))
        return out

    @staticmethod
    def docstring(text: str) -> str:
        """A class's docstring of the text, its first letter up, wrapped at 120 columns."""
        text = text.replace("\\", "\\\\").replace('"""', '\\"\\"\\"')
        lines = textwrap.wrap(f'"""{text[:1].upper() + text[1:]}."""', 116, break_long_words=False, break_on_hyphens=False)
        return "\n    ".join(lines)

    @staticmethod
    def field(name: str, written: str, annotation: str, default: str | None) -> str:
        """A field, with the dd name as its alias when Python spells it otherwise."""
        alias = f"alias={json.dumps(written)}" if name != written else ""
        if default == "{}":  # an empty map made new per instance, not deep-copied from a shared one (DS-1241)
            return f"    {name}: {annotation} = _pd.Field(default_factory=dict" + (f", {alias})" if alias else ")")
        if default is None:
            return f"    {name}: {annotation}" + (f" = _pd.Field({alias})" if alias else "")
        if alias:
            return f"    {name}: {annotation} = _pd.Field(default={default}, {alias})"
        return f"    {name}: {annotation} = {default}"

    def ref_names(self, r: Ref) -> tuple[str, str]:
        """A ref's property, which gives its typed targets, and its field, which holds the ids they have; a ref named as
        an attribute of its kind is (as attribute.owns, a flag and a ref) has its property named <name>_ref."""
        name = PyNames.field(r.name)
        ids = PyNames.field(name.rstrip("_") + ("_id" if r.max == 1 else "_ids"))
        return (name.rstrip("_") + "_ref" if self.shadowed(r) else name), ids

    def shadowed(self, r: Ref) -> bool:
        """Whether an attribute of the ref's kind has the ref's name: the attribute keeps the name and the alias."""
        owner = self.model.kinds.get(r.owner)
        return owner is not None and r.name in {a.name for a in self.model.attributes(owner)}

    def targets(self, target: str) -> str:
        """The annotation of a ref's targets: their classes, or the root for any kind."""
        return self.ROOT if target == "*" else " | ".join(self.names[t] for t in target.split("|"))

    def forward(self, r: Ref, name: str, field: str) -> str:
        """The property that gives a ref's typed targets."""
        what = self.targets(r.target)
        if r.max == 1:
            return (f"\n    @property\n    def {name}(self) -> {what} | None:\n        \"\"\"What {r.name} names.\"\"\"\n"
                    f"        return Index.of(self).one(self.{field})")
        return (f"\n    @property\n    def {name}(self) -> tuple[{what}, ...]:\n        \"\"\"What {r.name} names.\"\"\"\n"
                f"        return Index.of(self).many(self.{field})")

    def inverse(self, refs: list[Ref], name: str) -> str:
        """The property that gives, for an inverse, the entities whose refs name this one."""
        quoted = [json.dumps(self.key(r)) + "," for r in refs]
        if len(f"        return Index.of(self).sources(self, ({' '.join(quoted)}))") <= 120:
            keys = " ".join(quoted)
        else:
            keys = "".join(f"\n            {line}" for line in textwrap.wrap(" ".join(quoted), 108)) + "\n        "
        owners = " | ".join(dict.fromkeys(self.names[r.owner] for r in refs))
        written = refs[0].inverse
        return (f"\n    @property\n    def {name}(self) -> tuple[{owners}, ...]:\n        \"\"\"What names this one by"
                f" {written}.\"\"\"\n        return Index.of(self).sources(self, ({keys}))")

    def inverses(self, k: Kind) -> dict[str, list[Ref]]:
        """Each inverse that names the kind or one of its bases as a ref's target, by its Python name, with the refs it
        is the inverse of: a property on the kind gives the sources of all of them, its bases' among them."""
        out: dict[str, list[Ref]] = {}
        for r in self.model.refs_naming(k):
            out.setdefault(PyNames.field(r.inverse), []).append(r)
        return out

    def base_attributes(self, k: Kind) -> set[str]:
        """The Python names of its bases' attributes."""
        return {PyNames.field(a.name) for base in self.model.chain(k)[:-1] for a in base.own_attributes}

    def inherited(self, k: Kind) -> set[str]:
        """The Python names its bases' classes already have."""
        used: set[str] = set()
        for base in self.model.chain(k)[:-1]:
            for a in base.own_attributes:
                used.add(PyNames.field(a.name))
            for r in base.own_refs:
                used.update(self.ref_names(r))
        return used

    @staticmethod
    def key(r: Ref) -> str:
        """A ref's key in an Index: the kind that declares it and its name."""
        return f"{r.owner}/{r.name}"

    def tables_refs(self) -> str:
        """REFS, each kind's refs, its own and inherited, by key with the field holding them."""
        refs = []
        for k in self.model.order:
            rows = "".join(f"        ({json.dumps(self.key(r))}, {json.dumps(self.ref_names(r)[1])}),\n"
                           for r in self.model.refs(k))
            refs.append(f"    {json.dumps(k.qname)}: (\n{rows}    ),\n" if rows else f"    {json.dumps(k.qname)}: (),\n")
        return f"\n\nREFS: dict[str, tuple[tuple[str, str], ...]] = {{\n{''.join(refs)}}}\n"

    @staticmethod
    def generated(path: Path) -> bool:
        """Whether a file's first line is this generator's header."""
        with path.open(encoding="utf-8", errors="replace") as f:
            first = f.readline()
        return first.startswith("# Generated by driftdomain ") and "(python -m driftdomain.ir.pygenerator)" in first

    @staticmethod
    def write(out: Path, files: dict[str, str]) -> None:
        """The package into its folder: a generated module no longer written goes; a folder holding a .py this generator
        did not write is refused, nothing touched."""
        out.mkdir(parents=True, exist_ok=True)
        written = [f for f in sorted(out.glob("*.py")) if PyGenerator.generated(f)]
        if kept := [f.name for f in sorted(out.glob("*.py")) if f not in written]:
            raise ValueError(f"{out} holds files this generator did not write: {', '.join(kept)}")
        for stale in written:
            if stale.name not in files:
                stale.unlink()  # a module of a domain module no longer there
        for name, text in files.items():
            (out / name).write_text(text, encoding="utf-8", newline="\n")

    @staticmethod
    def main(argv: list[str] | None = None) -> int:
        """<ir.json> --out <folder> [--source S] [--revision R]: the domain's kinds as one Python package."""
        ap = argparse.ArgumentParser(prog="driftdomain.ir.pygenerator")
        ap.add_argument("ir", type=Path)
        ap.add_argument("--out", type=Path, required=True, help="the package's folder, written whole")
        ap.add_argument("--source", help="the domain as the header names it (default: the IR's path)")
        ap.add_argument("--revision")
        ap.add_argument("--design", type=Path, help="the package's design, a DriftSpec file, written beside it")
        ap.add_argument("--package", help="with --design: the design's package (driftspec@driftspec)")
        ap.add_argument("--module", default="kinds", help="with --design: the module the package is (default kinds)")
        ap.add_argument("--requirement", action="append", default=[], help="with --design: a requirement each part names")
        args = ap.parse_args(argv)
        if args.design and not args.package:
            ap.error("--design needs --package")
        try:
            generator = PyGenerator(Model.read(args.ir), args.source or str(args.ir), args.revision)
            files = generator.files()
        except ValueError as e:
            print(f"driftdomain.ir.pygenerator: {e}", file=sys.stderr)
            return 2
        try:
            PyGenerator.write(args.out, files)
        except ValueError as e:
            print(f"driftdomain.ir.pygenerator: {e}", file=sys.stderr)
            return 2
        if args.design:
            design = PyIRDesign(generator.model, args.package, args.module, args.requirement, generator.header())
            args.design.write_text(design.text(), encoding="utf-8", newline="\n")
        return 0


if __name__ == "__main__":
    sys.exit(PyGenerator.main())
