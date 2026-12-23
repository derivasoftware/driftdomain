"""Two names of a domain that would be one in the generated code (REQ-01821-1)."""
from __future__ import annotations

from collections.abc import Iterable

from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.kind import Kind
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names


class OneName:
    """What dd check refuses as one-name (drift::dd::OneName, whose words these are), for a document that comes to the
    generator without it: two of the entities and enums read together, two members of an entity, two values of an enum.
    The case of an entity's or an enum's name does not count: each has a header, and Windows has one file for Order.hpp and
    order.hpp."""

    def __init__(self, model: Model):
        self.model: Model = model
        self.said: list[str] = []
        self.told: set[frozenset[str]] = set()

    @staticmethod
    def check(model: Model) -> None:
        """Refuses the model when two of its names would be one, with every pair of them."""
        found = OneName(model)
        found.types()
        found.members()
        found.values()
        if found.said:
            raise ValueError("\n".join(found.said))

    def meet(self, named: Iterable[tuple[str, str]], of: str = "", caseless: bool = False) -> None:
        """Says each name, given after what it is, that meets an earlier one that is something else, a pair once."""
        first: dict[str, tuple[str, str]] = {}
        for what, name in named:
            key = Names.alike(name)
            other, had = first.setdefault(key.lower() if caseless else key, (what, name))
            pair = frozenset((what, other))
            if other == what or pair in self.told:
                continue
            self.told.add(pair)
            mine, its = Names.plain(name), Names.plain(had)
            are = f"are both {mine}" if mine == its else f"are {mine} and {its}, too alike,"
            self.said.append(f"one-name: {what} and {other}{of} {are} in the generated code; rename one")

    def name(self, domain: str, name: str) -> str:
        """An entity's or an enum's name with its domain's when several are read."""
        return f"{domain}:{name}" if len(self.model.domains) > 1 else name

    def enum(self, e: Enumeration) -> str:
        """What an enum is: a domain's, or a trait's, which is one however many domains use the trait."""
        return f"enum {e.name} of trait {e.trait}" if e.trait else f"enum {self.name(e.domain, e.name)}"

    def enums(self) -> dict[str, Enumeration]:
        """The domains' and the traits', by what each is."""
        return {self.enum(e): e for e in (*self.model.enums.values(), *(a.closed for k in self.model.order for a in k.own_attributes if a.closed))}

    def types(self) -> None:
        """Of the entities and the enums."""
        self.meet([*((f"entity {self.name(k.domain, k.name)}", k.name.rsplit(".", 1)[-1]) for k in self.model.order),
                   *((what, e.name.rsplit(".", 1)[-1]) for what, e in self.enums().items())], caseless=True)

    def members(self) -> None:
        """Of an entity's attributes, refs and inverses, with those it inherits; and of all the attributes, all the refs and
        all the inverses, as the C layer has a constant for each name."""
        for role in ("attribute", "inverse", "ref"):
            self.meet(one for k in self.model.order for one in self.of(k) if one[0].startswith(role + " "))
        for k in self.model.order:
            self.meet(self.of(k), f" of entity {self.name(k.domain, k.name)}")

    def of(self, k: Kind) -> list[tuple[str, str]]:
        """An entity's members, each after what it is."""
        return [*((f"attribute {a.name}", a.name) for a in self.model.attributes(k)), *((f"ref {r.name}", r.name) for r in self.model.refs(k)),
                *((f"inverse {r.inverse}", r.inverse) for r in self.model.refs_naming(k) if r.inverse)]

    def values(self) -> None:
        """Of an enum's values."""
        for e in self.enums().values():
            self.told.clear()  # another enum's values are others
            self.meet(((f"value {v}", v) for v in e.values), f" of enum {self.name(e.domain, e.name)}")
