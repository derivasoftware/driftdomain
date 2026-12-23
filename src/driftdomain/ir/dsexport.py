"""python -m driftdomain.ir.dsexport: a workspace ds exported, as the driftspec domain's instance document (DS-1027)."""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from driftdomain.streams import Streams



class DsExport:
    """ds export's model of a workspace as dd reads it over domains/driftspec: an instance document (each entity an
    instance of the domain's kind, its fields as attributes, its flags as true, its relations as the domain's refs), the
    table from ds's ids to dd's names, and what ds reported (its findings and coverage, each with its line). A field ds
    holds from the container (a module's language) is not written; a step's written name is its label (DS-1047), as the
    mapping's written_name says; each ref's targets are located where ds's relation is (ref_locations, DS-1048);
    `written` puts back what the export leaves out, as
    the author wrote it (a parameter's default): {name: {attribute: value}}."""

    KIND = {"package": "structure.package", "module": "structure.module", "requirement": "artefacts.requirement",
            "verification": "artefacts.verification", "constraint": "artefacts.constraint",
            "usecase": "artefacts.usecase", "interface": "structure.interface",
            "operation": "structure.members.operation", "class": "structure.class",
            "method": "structure.members.method", "function": "structure.function",
            "sequence": "behaviour.sequence", "message": "behaviour.message", "rule": "logic.rule",
            "definition": "logic.definition", "diagram": "views.diagram", "step": "views.step",
            "attribute": "structure.members.attribute", "operator": "structure.members.operator",
            "enum": "structure.enum", "frame": "behaviour.frame", "outcome": "artefacts.outcome",
            "state": "logic.state", "view": "behaviour.view", "deployment": "structure.deployment"}
    # per ds kind, the fields the domain declares a list<text> or a set: ds writes them as one text, its parts split at
    # the commas outside brackets (DS-1045)
    LISTS = {"attribute": {"types"}, "class": {"operators", "stereotypes"}, "constraint": {"bok", "tags"},
             "definition": {"parameters"}, "diagram": {"close", "exclude", "fold", "hide", "include", "open", "show", "unfold"},
             "enum": {"values"}, "function": {"escapes", "fails", "template", "types"}, "message": {"args", "expands-path"},
             "method": {"escapes", "fails", "template", "types"}, "operation": {"escapes", "fails", "types"},
             "operator": {"types"}, "requirement": {"tags"},
             "rule": {"verified-by"}, "sequence": {"types"}, "state": {"final"}, "step": {"focus", "highlight"},
             "usecase": {"escapes", "tags"}, "verification": {"tags", "tests"}}
    VISIBILITY = {"+": "public", "#": "protected", "-": "private"}  # ds writes a visibility as its sign, the domain's enum names it (protected: DS-1203)
    # contains as the domain's ref of that name, by the kinds it joins: a class's attributes and a module's, its
    # variables (ds's REQ-00981-1, DS-1117), as the domain holds them
    CONTAINS = {("diagram", "step"): "steps", ("class", "method"): "methods", ("interface", "operation"): "operations",
                ("class", "attribute"): "attributes", ("module", "attribute"): "attributes"}
    REFS = {"inherits", "satisfies", "refines", "verifies", "shows", "calls", "realises", "behaviour-of"}

    def __init__(self, export: dict, file: str, written: dict | None = None, revision: str | None = None,
                 named: dict | None = None):
        self.export: dict = export
        self.named: dict[str, str] = named or {}  # ds's kind keyword -> the attribute that holds its written name
        self.revision: str | None = revision
        self.file: str = file
        self.written: dict = written or {}
        self.kinds: dict[str, str] = {e["id"]: e["kind"] for e in export["entities"]}
        self.fields: dict[str, dict] = {e["id"]: e["fields"] for e in export["entities"]}
        self.parents: dict[str, str] = {r["to"]: r["from"] for r in export["relations"] if r["kind"] == "contains"}
        self.full: set[str] = self.shared()

    def name(self, id_: str) -> str:
        """dd's name for ds's id: no diagram:, no package@, no module the export declares, members and steps joined by
        dots: shop@store::Point::norm is Point.norm, diagram:WALK_Shop::2 is WALK_Shop.2. An id whose short name another
        id shares is named in full, its packages and modules joined by dots too: driftcore@drift@core::format is
        driftcore.drift.core.format beside driftspec.drift.ds.format (DS-1045)."""
        if id_ in self.full:
            return id_.removeprefix("diagram:").replace("::sequence::", ".").replace("@", ".").replace("::", ".")
        return self.short(id_)

    def short(self, id_: str) -> str:
        """The name with no package and no declared module, as `name` gives it to an id no other id shares it with."""
        n = id_.removeprefix("diagram:")
        package, at, rest = n.partition("@")
        if at:
            module, sep, inner = rest.partition("::")
            n = inner if sep and self.kinds.get(f"{package}@{module}") == "module" else rest
        return n.replace("::sequence::", ".").replace("::", ".")

    def shared(self) -> set[str]:
        """The ids whose short name another id has too."""
        by: dict[str, list[str]] = {}
        for i in self.kinds:
            by.setdefault(self.short(i), []).append(i)
        return {i for ids in by.values() if len(ids) > 1 for i in ids}

    def names(self) -> dict[str, str]:
        """ds's ids to dd's names, the longest id first, so a reader replaces none inside a longer one."""
        out = {i: self.name(i) for i in self.kinds}
        if len(set(out.values())) != len(out):
            raise ValueError("two of ds's ids give one dd name")
        return dict(sorted(out.items(), key=lambda kv: -len(kv[0])))

    def held(self, id_: str, field: str) -> bool:
        up = self.parents.get(id_)
        return field == "language" and up is not None and self.fields.get(up, {}).get(field) == self.fields[id_][field]

    @staticmethod
    def parameters(fields: dict) -> list[dict]:
        """A callable's or a template's parameters as records, name, type and default, as ds's binder holds them
        (Param): the export's param_records when it writes them (DS-1053), else each of the params text's parts, a name
        and the type after its colon, with no default, which that text leaves out (DS-1052)."""
        if "param_records" in fields:
            return fields["param_records"]
        out = []
        for part in (x.strip() for x in DsExport.top_level(fields.get("params", ""))):
            if part:
                name, colon, type_ = part.partition(":")
                out.append({"name": name.strip(), "type": type_.strip()} if colon else {"name": part})
        return out

    @staticmethod
    def top_level(text: str) -> list[str]:
        """A parameter list's parts, split at the commas outside brackets, so map<text, text> stays one type; the > of -> is no
        bracket."""
        parts, depth, start = [], 0, 0
        for i, c in enumerate(text):
            depth += c in "<([{"
            depth -= c in ")]}" or (c == ">" and text[i - 1:i] != "-")  # the > of -> closes nothing
            if c == "," and depth == 0:
                parts.append(text[start:i])
                start = i + 1
        return parts + [text[start:]]

    def listed(self, kind: str, field: str, value) -> object:
        """A field as the domain types it: a list's or a set's text as its parts, a visibility's sign as its name."""
        if field in self.LISTS.get(kind, ()) and isinstance(value, str):
            return [x.strip() for x in self.top_level(value) if x.strip()]
        if field == "visibility":
            return self.VISIBILITY.get(value, value)
        return value

    def attributes(self, e: dict) -> dict:
        out = {}
        for f, v in e["fields"].items():
            if f == "param_records" or self.held(e["id"], f):
                continue  # the records are read as params
            if f == "params":
                out[f] = self.parameters(e["fields"])
            else:
                out[f] = self.listed(e["kind"], f, v)
        for flag in e.get("flags", []):
            out[flag] = True
        if e["kind"] == "message":
            out["argc"] = int(out["argc"])
        if e["kind"] in self.named:
            out[self.named[e["kind"]]] = e["name"]
        out.update(self.written.get(self.name(e["id"]), {}))
        return out

    def refs(self) -> dict[str, dict[str, list[str]]]:
        """Each ref's targets in the order ds relates them, each once: ds relates a state to its subject once for each
        place that names it (DS-1119), and a ref names a target once, as its location is the first (DS-1048)."""
        out: dict[str, dict[str, list[str]]] = {}
        for r, kind in self.relations():
            targets = out.setdefault(r["from"], {}).setdefault(kind, [])
            if self.name(r["to"]) not in targets:
                targets.append(self.name(r["to"]))
        return out

    def ref_locations(self) -> dict[str, dict[str, dict[str, dict]]]:
        """Where each ref writes each target, as ds's relation is located: the first, when written twice (DS-1048)."""
        out: dict[str, dict[str, dict[str, dict]]] = {}
        for r, kind in self.relations():
            if "location" in r:
                at = out.setdefault(r["from"], {}).setdefault(kind, {})
                at.setdefault(self.name(r["to"]), {"file": self.file, "line": r["location"]["line"]})
        return out

    def relations(self) -> list[tuple[dict, str]]:
        """Each relation the domain holds as a ref, with that ref's name."""
        out = []
        for r in self.export["relations"]:
            kind = r["kind"] if r["kind"] in self.REFS else None
            if r["kind"] == "contains":
                kind = self.CONTAINS.get((self.kinds.get(r["from"]), self.kinds.get(r["to"])))
            if kind and r["from"] in self.kinds and r["to"] in self.kinds:
                out.append((r, kind))
        return out

    def instances(self, workspace: str) -> dict:
        refs, places = self.refs(), self.ref_locations()
        out = []
        for e in self.export["entities"]:
            one = {"kind": "driftspec:" + self.KIND[e["kind"]], "name": self.name(e["id"]), "attributes": self.attributes(e),
                   "refs": refs.get(e["id"], {}), "location": {"file": self.file, "line": e["location"]["line"]}}
            if e["id"] in places:
                one["ref_locations"] = places[e["id"]]
            out.append(one)
        return {"ir": "dd-ir/0", "workspace": workspace, "instances": out}

    def record(self) -> dict:
        """What ds reported: its findings and coverage, each its code, subject, message and line."""
        def kept(f: dict) -> dict:
            return {"code": f["code"], "subject": f.get("subject", ""), "message": f["message"],
                    "line": f["location"]["line"]}
        at = f" ({self.revision})" if self.revision else ""
        return {"about": f"ds check of {self.file}, recorded with ds {self.export.get('version', '?')}{at}: its export's "
                         "findings and coverage, each with its line (DS-1027)",
                "findings": [kept(f) for f in self.export["findings"]],
                "coverage": [kept(f) for f in self.export["coverage"]]}

    @staticmethod
    def named_of(mapping: dict) -> dict[str, str]:
        """The mapping's written_name, the one place it is said (DS-1048): ds's Kind Step is its keyword step."""
        return {kind.lower(): attribute for kind, attribute in mapping.get("written_name", {}).items()}

    @staticmethod
    def main(argv: list[str] | None = None) -> int:
        """<export.json> --out <dir> --stem <name> --mapping <json> [--written <json>] [--revision R]: writes <stem>.instances.json, <stem>.names.json and
        <stem>.ds.json in out, from `ds export <folder>` of a folder holding <stem>.ds."""
        Streams.utf8()
        ap = argparse.ArgumentParser(prog="driftdomain.ir.dsexport")
        ap.add_argument("export", type=Path)
        ap.add_argument("--out", type=Path, required=True)
        ap.add_argument("--stem", required=True)
        ap.add_argument("--written", type=Path)
        ap.add_argument("--revision", help="the ds the record was made with, beside its version: driftspec 62456d72")
        ap.add_argument("--mapping", type=Path, required=True,
                        help="its written_name: Kind -> attribute; driftspec's mappings/driftspec.json (DS-1190)")
        args = ap.parse_args(argv)
        written = json.loads(args.written.read_text(encoding="utf-8")) if args.written else {}
        x = DsExport(json.loads(args.export.read_text(encoding="utf-8")), f"{args.stem}.ds", written, args.revision,
                     DsExport.named_of(json.loads(args.mapping.read_text(encoding="utf-8"))))
        (args.out / f"{args.stem}.instances.json").write_text(DsExport.compact(x.instances(args.stem)), encoding="utf-8", newline="\n")
        for suffix, doc in (("names", x.names()), ("ds", x.record())):
            (args.out / f"{args.stem}.{suffix}.json").write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
        return 0

    @staticmethod
    def compact(document: dict) -> str:
        """The instance document as dd reads it fastest: each instance compact on a line of its own, so a reader's
        lexer meets no indentation and a diff still shows one instance a line (DS-1168)."""
        def one(value: object) -> str:
            return json.dumps(value, ensure_ascii=False, separators=(",", ":"))
        head = ",".join(f"{one(k)}:{one(v)}" for k, v in document.items() if k != "instances")
        lines = ",\n".join(one(instance) for instance in document["instances"])
        return "{" + head + (',"instances":[\n' + lines + "\n]}\n" if lines else ',"instances":[]}\n')


if __name__ == "__main__":
    sys.exit(DsExport.main())
