"""DS-960 phase 4, DS-999: what the rules a document writes cost dd check and the store generated from
domains/driftspec, as the document grows and the rules stay fixed.

A case of the rules oracle is grown: its module gains chains of four classes, each inheriting the one before, so every
rule ranges over more classes and a recursive definition (derives) reaches further. Each document is checked with its
rules and definitions and without them (the same document, the formulas dropped), each run timed whole, the best of
`--runs`. Writes one row per size: classes, then seconds for dd check and the store with and without the rules, then
the rules' own share in each (with - without).

    python tools/rule_bench.py --dd build/dd --store build/generated_driftspec_check --domain domains/driftspec \
        --case tests/fixtures/rules/cases/definitions --sizes 250 500 1000 2000 4000
"""
from __future__ import annotations

import argparse
import copy
import json
import subprocess
import tempfile
import time
from pathlib import Path

FORMULAS = ("driftspec:logic.rule", "driftspec:logic.definition")


def grown(case: dict, chains: int) -> dict:
    """The case with `chains` chains of four classes in its first module."""
    doc = copy.deepcopy(case)
    module = next(i for i in doc["instances"] if i["kind"] == "driftspec:structure.module")
    for c in range(chains):
        before = None
        for step in range(4):
            name = f"{module['name']}::G{c}x{step}"
            refs = {"inherits": [f"driftspec:{before}"]} if before else {}
            attributes = {"bases": before.rsplit("::", 1)[-1]} if before else {}
            doc["instances"].append({"kind": "driftspec:structure.class", "name": name, "attributes": attributes, "refs": refs})
            module["refs"].setdefault("classes", []).append(f"driftspec:{name}")
            before = name
    return doc


def without_formulas(doc: dict) -> dict:
    """The document with no rule and no definition: what checking it costs besides the rule language."""
    out = copy.deepcopy(doc)
    out["instances"] = [i for i in out["instances"] if i["kind"] not in FORMULAS]
    return out


def timed(command: list[str], runs: int) -> float:
    """The best wall time of `runs` runs, in seconds; the command must exit 0 or 1 (findings)."""
    best = float("inf")
    for _ in range(runs):
        start = time.perf_counter()
        done = subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=False)
        best = min(best, time.perf_counter() - start)
        if done.returncode not in (0, 1):
            raise SystemExit(f"{command[0]} failed: {done.stderr.decode()}")
    return best


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--dd", required=True)
    parser.add_argument("--store", required=True)
    parser.add_argument("--domain", required=True)
    parser.add_argument("--case", required=True)
    parser.add_argument("--sizes", type=int, nargs="+", default=[250, 500, 1000, 2000, 4000])
    parser.add_argument("--runs", type=int, default=3)
    args = parser.parse_args()
    case = json.loads((Path(args.case) / "instances.json").read_text())
    print("classes  dd+rules  dd-rules  store+rules  store-rules  dd-rule-share  store-rule-share")
    with tempfile.TemporaryDirectory() as tmp:
        for chains in args.sizes:
            doc = grown(case, chains)
            paths = {}
            for label, d in (("with", doc), ("without", without_formulas(doc))):
                paths[label] = Path(tmp) / f"{label}.json"
                paths[label].write_text(json.dumps(d))
            t = {(tool, label): timed(cmd + [str(paths[label])], args.runs)
                 for tool, cmd in (("dd", [args.dd, "check", args.domain]), ("store", [args.store]))
                 for label in ("with", "without")}
            classes = sum(1 for i in doc["instances"] if i["kind"] == "driftspec:structure.class")
            print(f"{classes:7d}  {t['dd', 'with']:8.3f}  {t['dd', 'without']:8.3f}  {t['store', 'with']:11.3f}  "
                  f"{t['store', 'without']:11.3f}  {t['dd', 'with'] - t['dd', 'without']:13.3f}  "
                  f"{t['store', 'with'] - t['store', 'without']:16.3f}", flush=True)


if __name__ == "__main__":
    main()
