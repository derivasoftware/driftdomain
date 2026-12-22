"""A loaded dd-ir/0 document, resolved for generation."""
from __future__ import annotations

import json
import re
from functools import cached_property
from pathlib import Path

from driftdomain.fingerprint import DomainFingerprint
from driftdomain.ir.attribute import Attribute
from driftdomain.ir.enumeration import Enumeration
from driftdomain.ir.kind import Kind
from driftdomain.ir.names import Names
from driftdomain.ir.ref import Ref
from driftdomain.ir.rule import Rule


class Model:
    """Every kind qualified, its descent, and its attributes, refs and rules as the instances of that kind carry them
    (inherited, from its traits, its own); the checks of each domain; the layers' refs on the kinds they join."""

    def __init__(self, doc: dict):
        if doc.get("ir") != "dd-ir/0":
            raise ValueError("not a dd-ir/0 document")
        self.doc: dict = doc
        if "bases" not in doc:
            raise ValueError("a dd-ir/0 document without the core's bases: read it again with this dd")
        self.bases: frozenset[str] = frozenset(doc["bases"]["entities"])  # the core's, as the reader wrote them (DS-1203)
        self.traits: dict[str, dict] = {t["name"]: t for t in doc.get("traits", [])}
        self.enums: dict[tuple[str, str], Enumeration] = {}
        self.kinds: dict[str, Kind] = {}
        self.checks: list[tuple[str, dict]] = []
        self.predicates: dict[str, tuple[str, dict]] = {}  # by name: its domain and its declaration
        self.renames: dict[tuple[str, str], tuple[str, str]] = {}  # (domain, core code) -> its own code and severity
        self.severities: dict[str, tuple[bool, bool]] = {}  # a declared severity -> (fails, kept apart) (DS-963)
        self.declared: dict[str, tuple[bool, bool, str]] = {}  # each as declared, its editor with it, to refuse a clash
        self.families: dict[tuple[str, str], str] = {}  # a domain's type family: (domain, name) -> the type it names
        self.domains: list[str] = [d["name"] for d in doc["domains"]]
        self.fingerprint: str = DomainFingerprint.of(doc)  # what its wheel says it was generated from (DS-1379)
        self.externals: list[str] = []  # the domains a layer's extend names and the document does not load (DS-1004)
        self._read_domains(doc["domains"])
        for layer in doc.get("layers", []):
            self._read_layer(layer)
        self.order: list[Kind] = self._order()
        self._apart()
        self._held_one_type()

    @staticmethod
    def read(path: Path) -> Model:
        """The model of the IR document at `path`."""
        return Model(json.loads(path.read_text(encoding="utf-8")))

    # ---- reading ---------------------------------------------------------------------------------------------------
    def _read_domains(self, domains: list[dict]) -> None:
        for d in domains:
            for t in d.get("traits", []):
                self.traits[t["name"]] = t
        for d in domains:
            self._read_names(d)
        for d in domains:
            for e in d.get("enums", []):
                self.enums[(d["name"], e["name"])] = Enumeration(d["name"], e["name"], list(e["values"]))
        for d in domains:
            for e in d["entities"]:
                self._kind(d["name"], e)
            for c in d.get("checks", []):
                self.checks += [(d["name"], each) for each in self._over_traits(d, c)]
            for p in d.get("predicates", []):
                self.predicates[p["name"]] = (d["name"], p)

    def _over_traits(self, d: dict, check: dict) -> list[dict]:
        """A check over a trait as one over each entity of the domain that uses it and descends from none that does, as
        the engine loads it (CheckLoader::overTraits, DS-1379); any other check, itself."""
        entities = {e["name"]: e for e in d["entities"]}
        at = next((i for i, b in enumerate(check.get("for", []))
                   if b.get("entity") not in entities and b.get("entity") in self.traits), None)
        if at is None:
            return [check]
        trait = check["for"][at]["entity"]

        def above(entity: dict) -> list[dict]:
            line: list[dict] = []
            while (entity := entities.get(entity["parent"])) and entity not in line:
                line.append(entity)
            return line
        out: list[dict] = []
        for e in d["entities"]:
            if trait in e.get("traits", []) and not any(trait in up.get("traits", []) for up in above(e)):
                bindings = [{**b, "entity": e["name"]} if i == at else b for i, b in enumerate(check["for"])]
                out += self._over_traits(d, {**check, "for": bindings})
        return out

    def _apart(self) -> None:
        """An enum with the C++ name of a kind of its domain (enum method and entity method) takes another."""
        taken = {(k.domain, Names.pascal(k.name)) for k in self.kinds.values()}
        for e in self.enums.values():
            e.clash = (e.domain, Names.pascal(e.name)) in taken

    def _read_names(self, d: dict) -> None:
        """A domain's type families and its renames of core findings."""
        for f in d.get("types", []):
            self.families[(d["name"], f["name"])] = f["base"]
        for r in d.get("renames", []):
            self.renames[(d["name"], r["core"])] = (r["code"], r["severity"])
        for s in d.get("severities", []):  # (fails, kept apart), as the engine's Codes reads them (DS-963)
            flags = []
            for key in ("fails", "kept_apart"):
                if not isinstance(s.get(key, False), bool):  # as CheckLoader::severity refuses it
                    raise ValueError(f"severity {s['name']}: {key} is not a bool")
                flags.append(s.get(key, False))
            row = (flags[0], flags[1], s.get("editor", "information"))
            if self.declared.setdefault(s["name"], row) != row:  # the editor too, as Codes compares it
                raise ValueError(f"severity {s['name']} is declared twice, differently")
            self.severities[s["name"]] = (row[0], row[1])

    def expand(self, domain: str, text: str, depth: int = 0) -> str:
        """A type text with each of the domain's type families in it replaced by the type it names, at any depth
        (`names` is `list<text>`, `map<text, name>` is `map<text, text>`), as the engine reads them since DS-971."""
        if depth > len(self.families):
            raise ValueError(f"{domain}: the type families in {text} name each other in a circle")
        return re.sub(r"[A-Za-z_][\w.\-]*", lambda m: self.expand(domain, self.families[(domain, m.group(0))], depth + 1)
                      if (domain, m.group(0)) in self.families else m.group(0), text)

    def _read_layer(self, layer: dict) -> None:
        for rel in layer.get("relations", []):
            source = rel["from"]["entity"]
            if source not in self.kinds:
                continue  # a layer over a domain not loaded adds nothing
            most = None if rel["to"].get("many", True) else 1
            self.kinds[source].own_refs.append(
                Ref(rel["name"], rel["to"]["entity"], 0, most, rel["base"], None, source, layer["name"]))
        for ext in layer.get("extensions", []):
            self._extend(layer["name"], ext)

    def _extend(self, layer: str, ext: dict) -> None:
        """An extend: the entity of a loaded domain takes the attributes, its descendants through it; of a domain not
        loaded, the domain is listed as not read; as the engine's IrLoader (DS-1004)."""
        entity = ext["entity"]
        domain = self.root(entity)
        if not domain:
            raise ValueError(f"layer {layer}: extend {entity} names no domain; a layer extends another domain's entity, domain:entity")
        if entity not in self.kinds:
            if domain not in {k.domain for k in self.kinds.values()}:
                if domain not in self.externals:
                    self.externals.append(domain)
                return
            raise ValueError(f"layer {layer}: extend {entity} names no entity of a domain that is loaded")
        k = self.kinds[entity]
        for a in ext.get("attributes", []):
            had = [q for q in self.kinds.values() if k in self.chain(q) or q in self.chain(k)
                   if any(x.name == a["name"] for x in q.own_attributes)]
            if had:
                raise ValueError(f"layer {layer}: extend {entity} declares {a['name']}, which {had[0].qname} already has")
            self._attributes_into(k, [a], k.name, {})

    @staticmethod
    def root(name: str) -> str:
        """The domain prefix of a written name, or empty: driftcore's QualifiedNames::split rule, as the engine reads it
        and the runtime's StoreBase::root repeats it (the name before a single colon not followed by /, with no space,
        tab or @). Keep the three in step."""
        colon = name.find(":")
        if colon <= 0 or colon + 1 >= len(name) or name[colon + 1] in ":/":
            return ""
        prefix = name[:colon]
        return "" if any(c in prefix for c in " \t@") else prefix

    def qualify(self, domain: str, name: str) -> str:
        """A name as the IR writes it, qualified by the domain it is written in when it has no domain prefix by the one
        split rule (root): a path's :: is no domain (DS-957)."""
        return name if self.root(name) else f"{domain}:{name}"

    def _enum(self, domain: str, name: str, trait_enums: dict[str, Enumeration]) -> Enumeration:
        if name in trait_enums:
            return trait_enums[name]
        if (domain, name) in self.enums:
            return self.enums[(domain, name)]
        raise ValueError(f"enum {name} is declared nowhere in {domain}")

    def _attribute(self, domain: str, a: dict, owner: str, trait_enums: dict[str, Enumeration]) -> Attribute:
        t = a["type"] if isinstance(a["type"], dict) else self.expand(domain, a["type"])
        enum = self._enum(domain, t["enum"], trait_enums) if isinstance(t, dict) else None
        inner = {} if enum else {w: self._enum(domain, w, trait_enums) for w in re.findall(r"[A-Za-z_][\w.\-]*", t)
                                 if w in trait_enums or (domain, w) in self.enums}
        return Attribute(a["name"], t, bool(a.get("optional")), a.get("default"), "default" in a, enum, owner,
                         bool(a.get("held")), inner, a.get("clause", ""))

    def _rule(self, r: dict, label_owner: str, domain: str) -> Rule:
        name = r.get("name") or "rule"
        code = r.get("code") or f"{r['severity'][0].upper()}-{label_owner.upper()}-{name.upper()}"
        return Rule(code, r["severity"], r["expr"], r.get("message"), name, domain)

    def _kind(self, domain: str, e: dict) -> None:
        qname = f"{domain}:{e['name']}"
        parent = None if e["parent"] in self.bases else self.qualify(domain, e["parent"])
        k = Kind(qname, domain, e["name"], parent, e.get("name_pattern"), e.get("revision"))
        k.abstract = bool(e.get("abstract"))  # DS-974: the generated load refuses an instance of it, as the engine
        for tname in e.get("traits", []):
            self._trait_into(k, tname)
        self._attributes_into(k, e.get("attributes", []), e["name"], {})
        for r in e.get("refs", []):
            self._ref_into(k, r, f"entity {k.qname}")
        for r in e.get("rules", []):
            k.own_rules.append(self._rule(r, e["name"], domain))
        self.kinds[qname] = k

    def _trait_into(self, k: Kind, tname: str) -> None:
        """What the trait gives the kind: its enums (declared once per domain), attributes, refs, rules and transitions."""
        t = self.traits[tname]
        tenums = {x["name"]: Enumeration(k.domain, x["name"], list(x["values"])) for x in t.get("enums", [])}
        for en in tenums.values():
            if (k.domain, en.name) not in self.enums:
                self.enums[(k.domain, en.name)] = en
                k.enums.append(en)
        self._attributes_into(k, t.get("attributes", []), tname, tenums)
        for r in t.get("refs", []):
            self._ref_into(k, r, f"trait {tname}")
        for r in t.get("rules", []):
            k.own_rules.append(self._rule(r, tname, k.domain))
        for tr in t.get("transitions", []):
            k.transitions.append((tr["attribute"], {tuple(x) for x in tr["edges"]}))

    def _attributes_into(self, k: Kind, attributes: list[dict], label: str, tenums: dict[str, Enumeration]) -> None:
        for a in attributes:
            k.own_attributes.append(self._attribute(k.domain, a, k.qname, tenums))
            for r in a.get("rules", []):
                k.own_rules.append(self._rule(r, label, k.domain))

    @staticmethod
    def _refuse_ref(r: dict, target: str, where: str) -> None:
        """A ref the engine's loader refuses (DeclReader), refused alike; `target` as written, * for any kind."""
        if target == "*" and r.get("inverse"):  # no kind carries it, so nothing could navigate it (DS-956)
            raise ValueError(f"{where}: ref {r['name']} names any kind, so it has no inverse {r['inverse']}")
        if r.get("ordered") and r["base"] != "contains":  # only what a ref holds has a place (DS-1044)
            raise ValueError(f"{where}: ref {r['name']} is ordered but does not contain")
        if r["name"] == "derived":  # derived is a ref's mark (DS-1084)
            raise ValueError(f"{where}: a ref is named derived, which is a ref's mark")
        if r["base"] == "derived":
            raise ValueError(f"{where}: ref {r['name']} has the base derived, which is a ref's mark")

    def _ref_into(self, k: Kind, r: dict, where: str) -> None:
        """The ref into the kind; `where` names its declaration (the entity or the trait) as the engine does."""
        target = r["target"] if isinstance(r["target"], str) else "|".join(r["target"])
        Model._refuse_ref(r, target, where)
        if target != "*":  # * names any kind (DS-956), qualified by nothing
            target = "|".join(self.qualify(k.domain, x.strip()) for x in target.split("|"))
        most = None if r.get("max") is None else int(r["max"])
        k.own_refs.append(Ref(r["name"], target, int(r["min"]), most, r["base"], r.get("inverse"), k.qname))
        for rr in r.get("rules", []):
            k.own_rules.append(self._rule(rr, k.name, k.domain))

    def _order(self) -> list[Kind]:
        """Every kind, bases before what descends from them, otherwise in declaration order."""
        out: list[Kind] = []
        seen: set[str] = set()
        for q in self.kinds:
            for k in self.chain(self.kinds[q]):
                if k.qname not in seen:
                    seen.add(k.qname)
                    out.append(k)
        return out

    # ---- what an instance of a kind carries ----------------------------------------------------------------------
    def _held_one_type(self) -> None:
        """A held value crosses kinds by its name (DS-962): one name held with two types is refused."""
        types: dict[str, tuple[object, str]] = {}
        for k in self.order:
            for a in k.own_attributes:
                if not a.held:
                    continue
                seen = types.setdefault(a.name, (a.type, a.owner))
                if seen[0] != a.type:
                    raise ValueError(f"{a.name} is held as {seen[0]} on {seen[1]} and as {a.type} on {a.owner}")

    def chain(self, kind: Kind) -> list[Kind]:
        """The kind and its ancestors, the root first."""
        out = []
        k = kind
        while k:
            out.insert(0, k)
            k = self.kinds.get(k.parent) if k.parent else None
        return out

    def attributes(self, kind: Kind) -> list[Attribute]:
        """Every attribute an instance of the kind has, its root's first."""
        return [a for k in self.chain(kind) for a in k.own_attributes]

    def refs(self, kind: Kind) -> list[Ref]:
        """Every ref an instance of the kind has, its root's first."""
        return [r for k in self.chain(kind) for r in k.own_refs]

    @cached_property
    def keys(self) -> dict[str, int]:
        """Each attribute and ref name any kind declares, numbered in name order: the store's key table, by which an
        instance's present and keys sets hold them (DS-1133)."""
        names = {m.name for k in self.kinds.values() for m in (*k.own_attributes, *k.own_refs)}
        return {n: i for i, n in enumerate(sorted(names))}

    def key(self, name: str) -> int:
        """The name's number in the key table; a name no kind declares has none."""
        if name not in self.keys:
            raise ValueError(f"{name} is no attribute or ref any kind declares")
        return self.keys[name]

    def rules(self, kind: Kind) -> list[Rule]:
        """Every rule an instance of the kind runs, its root's first."""
        return [r for k in self.chain(kind) for r in k.own_rules]

    def transitions(self, kind: Kind) -> list[tuple[str, set]]:
        """Every attribute's allowed moves, its root's first."""
        return [t for k in self.chain(kind) for t in k.transitions]

    def named(self, kind: Kind) -> bool:
        """Whether the kind's struct carries the instance's name, as member name. Not when a kind of its tree declares an
        attribute of that name, whose member it is (DS-1363): the name is the store's Instance's in either case."""
        root = self.chain(kind)[0]
        return not any(a.name == "name" for k in self.concrete(root.qname) for a in k.own_attributes)

    def pattern(self, kind: Kind) -> str | None:
        """The name pattern nearest the kind in its descent, or None."""
        for k in reversed(self.chain(kind)):
            if k.name_pattern:
                return k.name_pattern
        return None

    def revision(self, kind: Kind) -> str | None:
        """Where a name's revision starts for the kind, its own or inherited (KindMerger), or None: its names carry
        none."""
        for k in reversed(self.chain(kind)):
            if k.revision:
                return k.revision
        return None

    def descends(self, kind: str, ancestor: str) -> bool:
        """Whether the kind is the ancestor or descends from it."""
        k = self.kinds.get(kind)
        while k:
            if k.qname == ancestor:
                return True
            k = self.kinds.get(k.parent) if k.parent else None
        return False

    def concrete(self, ancestor: str) -> list[Kind]:
        """Every kind that is the ancestor or descends from it, in the model's order; a ref's target may name several,
        joined by |, or any kind (*). Read from each kind's descendants, gathered once (DS-1276)."""
        if ancestor == "*":
            return list(self.order)
        found = self._concrete.get(ancestor)
        if found is None:
            kinds = {k.qname: k for a in ancestor.split("|") for k in self._descendants.get(a.strip(), ())}
            found = self._concrete[ancestor] = sorted(kinds.values(), key=self.position)
        return list(found)

    def position(self, kind: Kind) -> int:
        """The kind's place in the model's order."""
        return self._positions[kind.qname]

    @cached_property
    def _positions(self) -> dict[str, int]:
        return {k.qname: i for i, k in enumerate(self.order)}

    @cached_property
    def _descendants(self) -> dict[str, list[Kind]]:
        """Each kind's qname -> the kind and every kind that descends from it, in the model's order."""
        out: dict[str, list[Kind]] = {}
        for k in self.order:
            for a in self.chain(k):
                out.setdefault(a.qname, []).append(k)
        return out

    @cached_property
    def _concrete(self) -> dict[str, list[Kind]]:
        return {}

    def refs_naming(self, kind: Kind) -> list[Ref]:
        """Every ref with an inverse whose target names the kind or one of its bases (any kind, *, aside), in the model's
        order: read from the refs by target, gathered once (DS-1278)."""
        found = {id(r): (i, r) for c in self.chain(kind) for i, r in self._inverse_targets.get(c.qname, ())}
        return [r for _, r in sorted(found.values(), key=lambda p: p[0])]

    @cached_property
    def _inverse_targets(self) -> dict[str, list[tuple[int, Ref]]]:
        """Each kind's qname -> the refs with an inverse whose target names it, each numbered in the model's order."""
        out: dict[str, list[tuple[int, Ref]]] = {}
        refs = (r for other in self.order for r in other.own_refs)
        for i, r in enumerate(refs):
            if r.inverse and r.target != "*":
                for t in dict.fromkeys(r.target.split("|")):
                    out.setdefault(t, []).append((i, r))
        return out

    def inverse(self, kind: str, name: str) -> Ref | None:
        """The first ref whose inverse is `name` and whose target (one of them) is `kind` or one of its ancestors."""
        found = self.inverses(kind, name)
        return found[0] if found else None

    def inverses(self, kind: str, name: str) -> list[Ref]:
        """Every ref whose inverse is `name` and whose target (one of them) is `kind` or one of its ancestors: a
        trait's ref is one per kind that has the trait, and its inverse reads them all (Workspace::inverse)."""
        return [r for k in self.order for r in k.own_refs
                if r.inverse == name and any(self.descends(kind, a.strip()) for a in r.target.split("|"))]

    def ref(self, kind: str, name: str) -> Ref | None:
        """The kind's ref of that name, or None."""
        return next((r for r in self.refs(self.kinds[kind]) if r.name == name), None)

    def attribute(self, kind: str, name: str) -> Attribute | None:
        """The kind's attribute of that name, or None."""
        return next((a for a in self.attributes(self.kinds[kind]) if a.name == name), None)
