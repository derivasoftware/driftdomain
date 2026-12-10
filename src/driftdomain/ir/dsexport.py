"""python -m driftdomain.ir.dsexport: a workspace ds exported, as the driftspec domain's instance document (DS-1027)."""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


class DsExport:
    """ds export's model of a workspace as dd reads it over domains/driftspec: an instance document (each entity an
    instance of the domain's kind, its fields as attributes, its flags as true, its relations as the domain's refs), the
    table from ds's ids to dd's names, and what ds reported (its findings and coverage, each with its line). A field ds
    holds from the container (a module's language) is not written; a step's written name is its label (DS-1047);
    `written` puts back what the export leaves out, as
    the author wrote it (a parameter's default): {name: {attribute: value}}."""

    KIND = {"package": "structure.package", "module": "structure.module", "requirement": "artefacts.requirement",
            "verification": "artefacts.verification", "constraint": "artefacts.constraint",
            "usecase": "artefacts.usecase", "interface": "structure.interface",
            "operation": "structure.members.operation", "class": "structure.class",
            "method": "structure.members.method", "function": "structure.function",
            "sequence": "behaviour.sequence", "message": "behaviour.message", "rule": "logic.rule",
            "definition": "logic.definition", "diagram": "views.diagram", "step": "views.step"}
    LISTS = {"tests"}
    NAMED = {"step": "label"}  # a kind whose written name the domain holds as an attribute (DS-1047)
    CONTAINS = {("diagram", "step"): "steps", ("class", "method"): "methods", ("interface", "operation"): "operations"}
    REFS = {"inherits", "satisfies", "refines", "verifies", "shows", "calls", "realises"}

    def __init__(self, export: dict, file: str, written: dict | None = None, revision: str | None = None):
        self.export: dict = export
        self.revision: str | None = revision
        self.file: str = file
        self.written: dict = written or {}
        self.kinds: dict[str, str] = {e["id"]: e["kind"] for e in export["entities"]}
        self.fields: dict[str, dict] = {e["id"]: e["fields"] for e in export["entities"]}
        self.parents: dict[str, str] = {r["to"]: r["from"] for r in export["relations"] if r["kind"] == "contains"}

    def name(self, id_: str) -> str:
        """dd's name for ds's id: no diagram:, no package@, no module the export declares, members and steps joined by
        dots: shop@store::Point::norm is Point.norm, diagram:WALK_Shop::2 is WALK_Shop.2."""
        n = id_.removeprefix("diagram:")
        package, at, rest = n.partition("@")
        if at:
            module, sep, inner = rest.partition("::")
            n = inner if sep and self.kinds.get(f"{package}@{module}") == "module" else rest
        return n.replace("::sequence::", ".").replace("::", ".")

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

    def attributes(self, e: dict) -> dict:
        out = {}
        for f, v in e["fields"].items():
            if f == "param_records" or self.held(e["id"], f):
                continue  # the records are read as params
            if f == "params":
                out[f] = self.parameters(e["fields"])
            else:
                out[f] = [x.strip() for x in v.split(",") if x.strip()] if f in self.LISTS else v
        for flag in e.get("flags", []):
            out[flag] = True
        if e["kind"] == "message":
            out["argc"] = int(out["argc"])
        if e["kind"] in self.NAMED:
            out[self.NAMED[e["kind"]]] = e["name"]
        out.update(self.written.get(self.name(e["id"]), {}))
        return out

    def refs(self) -> dict[str, dict[str, list[str]]]:
        out: dict[str, dict[str, list[str]]] = {}
        for r in self.export["relations"]:
            kind = r["kind"] if r["kind"] in self.REFS else None
            if r["kind"] == "contains":
                kind = self.CONTAINS.get((self.kinds.get(r["from"]), self.kinds.get(r["to"])))
            if kind and r["from"] in self.kinds and r["to"] in self.kinds:
                out.setdefault(r["from"], {}).setdefault(kind, []).append(self.name(r["to"]))
        return out

    def instances(self, workspace: str) -> dict:
        refs = self.refs()
        return {"ir": "dd-ir/0", "workspace": workspace, "instances": [
            {"kind": "driftspec:" + self.KIND[e["kind"]], "name": self.name(e["id"]), "attributes": self.attributes(e),
             "refs": refs.get(e["id"], {}), "location": {"file": self.file, "line": e["location"]["line"]}}
            for e in self.export["entities"]]}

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
    def main(argv: list[str] | None = None) -> int:
        """<export.json> --out <dir> --stem <name> [--written <json>] [--revision R]: writes <stem>.instances.json, <stem>.names.json and
        <stem>.ds.json in out, from `ds export <folder>` of a folder holding <stem>.ds."""
        ap = argparse.ArgumentParser(prog="driftdomain.ir.dsexport")
        ap.add_argument("export", type=Path)
        ap.add_argument("--out", type=Path, required=True)
        ap.add_argument("--stem", required=True)
        ap.add_argument("--written", type=Path)
        ap.add_argument("--revision", help="the ds the record was made with, beside its version: driftspec 62456d72")
        args = ap.parse_args(argv)
        written = json.loads(args.written.read_text()) if args.written else {}
        x = DsExport(json.loads(args.export.read_text()), f"{args.stem}.ds", written, args.revision)
        for suffix, doc in (("instances", x.instances(args.stem)), ("names", x.names()), ("ds", x.record())):
            (args.out / f"{args.stem}.{suffix}.json").write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n")
        return 0


if __name__ == "__main__":
    sys.exit(DsExport.main())
