#!/usr/bin/env python3
"""The rule language's fixtures, made from ds (DS-960): fixture tooling, not a part of driftdomain.

  rule_fixtures.py corpus --check|--sync DRIFTSPEC   whether tests/fixtures/rules/corpus still is ds's grammar corpus
                                                     (grammar/test/corpus/{logic,details}.txt of that checkout's HEAD);
                                                     --sync copies them over
  rule_fixtures.py case DS IR DESIGN OUT             a case for test_rules_oracle: DESIGN (a folder of .ds files) exported
                                                     by DS (ds export), written as OUT/instances.json, an instance
                                                     document of the driftspec domain whose dd-ir/0 document is IR (dd
                                                     read domains/driftspec), and OUT/findings.json, ds's findings of the
                                                     rule language (E-SYNTAX of a rule's clause aside: dd reads clauses
                                                     ds already parsed); each instance at its place in the
                                                     design, each finding at ds's (file relative to DESIGN, line;
                                                     DS-1016), each rule's and definition's clause lines with
                                                     their parts' places (ds 0.3.39 on, DS-1019)

An entity of the export is an instance of the domain's kind of its short name, named by its id; its fields are the
attributes that kind declares, typed as it declares them (a names field split at its commas), each flag a bool attribute
of its name written true; a relation is the ref of
that name the kind has, `contains` the ref whose base is contains that reaches the held entity's kind. A ref's target
is written domain-qualified (driftspec:p@m::C), as a ds id holds a `:`. What has no place in the domain is left out
and counted on stderr.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys

CODES = ("E-RULE-UNKNOWN", "E-RULE-ARITY", "E-RULE-UNSAFE", "E-RULE-PATTERN", "E-RULE-RESERVED", "W-RULE-NEVER-MATCHES",
         "E-RULE-BROKEN", "E-RULE-UNSTRATIFIED")
CORPUS = ("logic.txt", "details.txt")


class RuleFixtures:
    """The driftspec domain's kinds as an export's entities map onto them, and the conversion itself."""

    def __init__(self, ir, design="."):
        self.design = design
        domain = ir["domains"][0]
        self.domain = domain["name"]
        self.traits = {t["name"]: t for t in domain.get("traits", []) + ir.get("traits", [])}
        self.entities = {e["name"]: e for e in domain["entities"]}
        self.short = {}
        for name in self.entities:
            self.short.setdefault(name.rsplit(".", 1)[-1], name)
        self.left = {}

    def merged(self, name, key):
        """What a kind declares under `key` (attributes, refs), with its parents' and its traits'."""
        out, seen, pending = [], set(), [name]
        while pending:
            n = pending.pop()
            if n in seen or (n not in self.entities and n not in self.traits):
                continue
            seen.add(n)
            decl = self.entities.get(n) or self.traits[n]
            out.extend(decl.get(key, []))
            pending.extend(decl.get("traits", []))
            if decl.get("parent") in self.entities:
                pending.append(decl["parent"])
        return out

    def lineage(self, name):
        """The kind and every kind it derives from."""
        out = []
        while name in self.entities:
            out.append(name)
            name = self.entities[name].get("parent")
        return out

    def value(self, attribute, text):
        kind = attribute["type"]
        if kind in ("names", "list<text>", "set<text>", "list<name>", "set<name>"):
            return [v.strip() for v in text.split(",") if v.strip()]
        if kind == "bool":
            return text == "true"
        if kind == "int" and text.lstrip("-").isdigit():
            return int(text)
        return text

    def skip(self, what):
        self.left[what] = self.left.get(what, 0) + 1

    def ref(self, kind, relation, target_kind):
        refs = self.merged(kind, "refs")
        for r in refs:
            if r["name"] == relation:
                return r["name"]
        if relation != "contains" or target_kind is None:
            return None
        for r in refs:
            targets = r["target"] if isinstance(r["target"], list) else [r["target"]]
            if r.get("base") == "contains" and ("*" in targets or set(targets) & set(self.lineage(target_kind))):
                return r["name"]
        return None

    def instances(self, export):
        kinds = {}
        out = []
        for e in export["entities"]:
            kind = self.short.get(e["kind"])
            if e.get("expected") or kind is None:
                self.skip(f"entity of kind {e['kind']}")
                continue
            kinds[e["id"]] = kind
            declared = {a["name"]: a for a in self.merged(kind, "attributes")}
            attributes = {}
            for field, text in e["fields"].items():
                if field in declared and isinstance(text, str):
                    attributes[field] = self.value(declared[field], text)
                else:
                    self.skip(f"field {field}")
            for flag in e.get("flags", []):  # a flag is a bool attribute the kind declares, written true
                if declared.get(flag, {}).get("type") == "bool":
                    attributes[flag] = True
                else:
                    self.skip(f"flag {flag}")
            instance = {"kind": f"{self.domain}:{kind}", "name": e["id"], "attributes": attributes, "refs": {}}
            if e.get("location", {}).get("file"):
                instance["location"] = self.place(e["location"])
            if e.get("clauses"):  # a rule's or a definition's clause lines, each part's place (DS-1019)
                instance["clauses"] = [{"key": c["key"], "location": self.place(c["location"]),
                                        "parts": [self.place(p) for p in c["parts"]]} for c in e["clauses"]]
            out.append(instance)
        by_name = {i["name"]: i for i in out}
        for r in export["relations"]:
            source = by_name.get(r["from"])
            name = self.ref(kinds[r["from"]], r["kind"], kinds.get(r["to"])) if source else None
            if name is None or r["to"] not in kinds:
                self.skip(f"relation {r['kind']}")
                continue
            targets = source["refs"].setdefault(name, [])
            if f"{self.domain}:{r['to']}" not in targets:
                targets.append(f"{self.domain}:{r['to']}")
        return {"ir": "dd-ir/0", "workspace": "rules", "instances": out}

    def place(self, location):
        """A ds location as dd reads one: the file relative to the design, the line."""
        return {"file": os.path.relpath(location["file"], self.design), "line": location["line"]}

    def findings(self, export):
        out = []
        for f in export["findings"]:
            if f["code"] not in CODES:
                continue
            said = {"code": f["code"], "subject": f["subject"], "message": f["message"]}
            if f.get("location", {}).get("file"):
                said["location"] = self.place(f["location"])
            out.append(said)
        return out


def corpus(mode, driftspec):
    here = pathlib.Path(__file__).resolve().parent.parent / "tests/fixtures/rules/corpus"
    stale = [f for f in CORPUS if (here / f).read_bytes() != (pathlib.Path(driftspec) / "grammar/test/corpus" / f).read_bytes()]
    if mode == "--sync":
        for f in stale:
            shutil.copyfile(pathlib.Path(driftspec) / "grammar/test/corpus" / f, here / f)
    print(f"{len(stale)} of {len(CORPUS)} files differ from {driftspec}" + (" (copied)" if mode == "--sync" and stale else ""))
    return 1 if stale and mode == "--check" else 0


def case(ds, ir, design, out):
    export = json.loads(subprocess.run([ds, "export", design], capture_output=True, encoding="utf-8", check=False).stdout)
    fixtures = RuleFixtures(json.loads(pathlib.Path(ir).read_text(encoding="utf-8")), design)
    target = pathlib.Path(out)
    target.mkdir(parents=True, exist_ok=True)
    (target / "instances.json").write_text(json.dumps(fixtures.instances(export), indent=2) + "\n", encoding="utf-8")
    (target / "findings.json").write_text(json.dumps(fixtures.findings(export), indent=2) + "\n", encoding="utf-8")
    for what, n in sorted(fixtures.left.items()):
        print(f"left out: {n} {what}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "corpus" and sys.argv[2] in ("--check", "--sync"):
        sys.exit(corpus(sys.argv[2], sys.argv[3]))
    if len(sys.argv) == 6 and sys.argv[1] == "case":
        sys.exit(case(*sys.argv[2:]))
    sys.exit(__doc__)
