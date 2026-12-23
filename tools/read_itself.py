#!/usr/bin/env python3
"""Every domain of the repository held to dd's own domain, by the wheel built from it (DS-1204, REQ-01802-1).

    tools/read_itself.py --driftspec FOLDER [--write]

dd is a client of itself here, from outside: `dd read --as domains/driftdomain` writes each domain as instances of dd's own,
and driftdomain_design, the wheel of domains/driftdomain/CMakeLists.txt, finds what is wrong in them. The domains are those of
tests/fixtures, each the outermost folder dd reads whole, or a file; driftspec's, at the folder given; and dd's own.

A finding in a domain dd reads is a fault of dd's domain or of dd, so any but a name of a domain not loaded fails; those that
are broken on purpose are in tests/fixtures/design. All that is found is held to tests/fixtures/design/findings.txt, which an
earlier version wrote: a change of dd that reads its own domain and every other wrongly in the same way shows there. --write
writes it. 0: as held; 1: not; 77: driftdomain or driftdomain_design is not installed.
"""
from __future__ import annotations

import argparse
import difflib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / "tests" / "fixtures"
BROKEN = FIXTURES / "design"
HELD = BROKEN / "findings.txt"
LANGUAGE = ROOT / "domains" / "driftdomain"


class Reading:
    """What dd's own domain finds in each domain, a line each, and what of it no correct domain has."""

    def __init__(self, dd: Path, design):
        self.dd: Path = dd
        self.design = design
        self.lines: list[str] = []
        self.wrong: list[str] = []
        self.count: int = 0

    def run(self, *arguments: object) -> subprocess.CompletedProcess:
        return subprocess.run([str(a) for a in (self.dd, *arguments)], capture_output=True, encoding="utf-8")

    def folder(self, folder: Path) -> None:
        """The domains under a folder: itself when dd reads it whole, else those of what it holds."""
        if not any(folder.rglob("*.dd")):
            return
        if self.run("read", folder).returncode == 0:
            self.domain(folder.relative_to(ROOT).as_posix(), folder)
            return
        for inner in sorted(folder.iterdir()):
            if inner.is_dir():
                self.folder(inner)
            elif inner.suffix == ".dd":
                self.domain(inner.relative_to(ROOT).as_posix(), inner)

    def domain(self, name: str, path: Path) -> None:
        if self.run("read", path).returncode != 0:
            self.lines.append(f"{name}: dd read refuses it")
            return
        written = self.run("read", "--as", LANGUAGE, path)
        if written.returncode != 0:
            self.wrong.append(f"{name}: {written.stderr.strip()}")
            return
        self.count += 1
        store = self.design.Store()
        store.load(written.stdout)
        store.check()  # findings_json writes what it found, and nothing before it
        loaded = {i["name"] for i in json.loads(written.stdout)["instances"] if i["kind"] == "driftdomain:files.domain"}
        findings = json.loads(store.findings_json())["findings"]
        if not findings:
            self.lines.append(f"{name}: nothing")
        for found in findings:
            at = found.get("location") or {}
            line = f"{name}: {found['severity']} {found['code']} {at.get('file', '')}:{at.get('line', '')} {found['message']}"
            self.lines.append(line)
            elsewhere = found["code"] == "N-REF-OPEN" and self.named(found["message"]) not in loaded
            if not elsewhere and not path.is_relative_to(BROKEN):
                self.wrong.append(line)

    @staticmethod
    def named(message: str) -> str:
        """The domain of what an open name names: driftdomain:<domain>:<name>."""
        parts = message.rsplit(" names ", 1)[-1].split(",", 1)[0].split(":")
        return parts[1] if len(parts) > 2 else ""


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").split("\n", 1)[0])
    parser.add_argument("--write", action="store_true", help="write what is found instead of comparing it")
    parser.add_argument("--driftspec", type=Path, required=True, help="driftspec's domain, at the pin")
    asked = parser.parse_args(argv)
    try:
        import driftdomain_design

        from driftdomain.installed import Installed
    except ImportError as missing:
        print(f"read_itself: {missing}: install driftdomain and the wheel of domains/driftdomain")
        return 77
    reading = Reading(Installed().dd(), driftdomain_design)
    reading.folder(FIXTURES)
    reading.domain("domains/driftdomain", LANGUAGE)
    reading.domain("driftspec at its pin", asked.driftspec)
    found = "".join(f"{line}\n" for line in reading.lines)
    if asked.write:
        HELD.write_text(found, encoding="utf-8")
    held = HELD.read_text(encoding="utf-8") if HELD.exists() else ""
    changed = "".join(difflib.unified_diff(held.splitlines(True), found.splitlines(True), "held", "found"))
    for line in reading.wrong:
        print(f"read_itself: in a correct domain: {line}")
    print(changed, end="")
    print(f"read_itself: {reading.count} domains read by dd's own, {len(reading.wrong)} findings in correct ones"
          + (", not what findings.txt holds: look at each, then --write" if changed else ""))
    return 1 if changed or reading.wrong else 0


if __name__ == "__main__":
    sys.exit(main())
