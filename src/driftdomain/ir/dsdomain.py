"""DsDomain: a dd-ir/0 document of the driftspec domain as ds's checker sees it (DS-968)."""
from __future__ import annotations


class DsDomain:
    """The driftspec domain read for ds's own code: each entity with what its parents and traits give it, the C++
    Kind enumerator it is (by the mapping's identity order, the generator's side: mappings/driftspec.json), the
    kinds that may hold it, and where a ref's inverse comes from."""

    def __init__(self, ir: dict, mapping: dict):
        self.domain: dict = ir["domains"][0]
        self.entities: dict = {e["name"]: e for e in self.domain["entities"]}
        self.traits: dict = {t["name"]: t for t in ir.get("traits", []) + self.domain.get("traits", [])}
        self.enums: dict = {e["name"]: e["values"] for e in self.domain.get("enums", [])}
        self.identity: list[str] = list(mapping.get("identity", []))
        self.parents_order: dict = dict(mapping.get("parents", {}))
        self.diagram_name_codes: set = set(mapping.get("diagram_name_codes", []))  # their messages drop diagram: (DS-1047)
        self.written_name: dict = dict(mapping.get("written_name", {}))  # kind -> the attribute ds keeps as Entity::name
        self.steps: dict = dict(mapping.get("steps", {}))  # ds's check step -> the relations it makes, * every one (DS-1070)
        self.table: list[str] = list(mapping.get("table", []))  # the order ds's metamodel lists its kinds in (DS-1189)
        self.fields_order: dict = dict(mapping.get("fields", {}))  # kind -> its fields in its table's order, where not declared so
        self.families: dict = dict(mapping.get("families", {}))  # a map attribute -> the key ds writes for it, where not <name>.*

    def kind(self, entity: str) -> str | None:
        """The Kind enumerator an entity is, matched by its last segment (usecase is UseCase); None when ds has none."""
        short = entity.split(".")[-1].replace("-", "")
        return next((k for k in self.identity if k.lower() == short), None)

    def kinds(self, entity: str, module: str | None = None) -> list[str]:
        """The kinds of ds a check over `entity` is asked of, in the identity order: its own, or, over a base that is
        none, every kind descending from it (DS-1032); with `module`, only those of that module."""
        own = self.kind(entity)
        names = [entity] if own else [n for n in self.entities if self.kind(n) and self.descends(n, entity)]
        found = {self.kind(n) for n in names if module is None or self.entities[n].get("module", [None])[0] == module}
        return [k for k in self.identity if k in found]

    def chain(self, entity: str) -> list[dict]:
        """The entity and its ancestors in the domain, the root first."""
        out = []
        e = self.entities.get(entity)
        while e is not None:
            out.insert(0, e)
            e = self.entities.get(e.get("parent"))
        return out

    def descends(self, entity: str, ancestor: str) -> bool:
        return any(e["name"] == ancestor for e in self.chain(entity))

    def carries(self, entity: str, trait: str) -> bool:
        """Whether it carries the trait, itself or through an ancestor."""
        return any(trait in e.get("traits", []) for e in self.chain(entity))

    def members(self, entity: str, what: str, own: bool = False) -> list[dict]:
        """Its attributes or refs (`what`) in declaration order, a trait's before the entity's own; with `own`, only
        what it declares itself and through its traits, not its ancestors'."""
        chain = self.chain(entity)[-1:] if own else self.chain(entity)
        out: dict = {}
        for e in chain:
            for t in e.get("traits", []):
                for m in self.traits.get(t, {}).get(what, []):
                    out[m["name"]] = m
            for m in e.get(what, []):
                out[m["name"]] = m
        return list(out.values())

    def member(self, entity: str, what: str, name: str) -> dict | None:
        return next((m for m in self.members(entity, what) if m["name"] == name), None)

    @staticmethod
    def targets(ref: dict) -> list[str]:
        t = ref["target"]
        return list(t) if isinstance(t, list) else [t]

    def inverse(self, entity: str, name: str) -> dict | None:
        """The ref, on any entity or trait, whose inverse `name` reaches `entity`."""
        for e in self.entities.values():
            for r in self.members(e["name"], "refs"):
                if r.get("inverse") == name and any(self.descends(entity, t) for t in self.targets(r)):
                    return r
        return None

    def holders(self, entity: str) -> list[str]:
        """The kinds it may be declared inside: every kind with a contains ref to it, in identity order, or in the
        mapping's order where it gives one."""
        kind = self.kind(entity)
        if kind in self.parents_order:
            return list(self.parents_order[kind])
        found = set()
        for e in self.entities.values():
            holder = self.kind(e["name"])
            if holder and any(r.get("base") == "contains" and entity in self.targets(r) for r in self.members(e["name"], "refs")):
                found.add(holder)
        return [k for k in self.identity if k in found]

    def module_entities(self, module: str) -> list[str]:
        """The entities a module declares that are a ds kind, in identity order."""
        named = {self.kind(e["name"]): e["name"] for e in self.domain["entities"]
                 if e.get("module", [None])[0] == module and self.kind(e["name"])}
        return [named[k] for k in self.identity if k in named]
