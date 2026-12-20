"""The files driftdomain generates from its own metadomain, made again and compared byte for byte (DS-1353, REQ-01754-1).

driftdomain's dd draws its instances as its domain, the metadomain (domains/driftdomain), says: each kind's drawn block,
which the look generator writes as dd's layer of rules, src/dd/SceneLooks.cpp, checked in and compiled as any other
source. This makes it again with the dd and the generators of the driftdomain installed in the Python that runs it (a
wheel; or, with none installed, a checkout's build/dd and src), in a folder apart, and compares it with the checked-in
copy: 0 when every file is the same, 1 naming each that differs, 77 saying why when there is no dd to read the domain.
With --write it writes them in place: after a change of the metadomain or of the generator, build dd and run
tools/regenerate.py --write, then tools/regenerate.py. The regenerate job installs the wheel the pipeline built and runs
it. The files name no revision and no version: the generator and the domain are in the same commit.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

try:
    from driftdomain.installed import Installed
except ImportError:  # a checkout with nothing installed: its own generators, and its build/dd
    sys.path.insert(0, str(ROOT / "src"))
    from driftdomain.installed import Installed
from driftdomain.ir.lookgenerator import LookGenerator


class Regenerate:
    """driftdomain's files generated from its metadomain, made again against the checked-in copies."""

    SKIP = 77
    DOMAIN = "domains/driftdomain"
    # each generated file: where it is kept, and how the look generator writes it (dd's layer of rules, REQ-01751-2)
    LOOKS = "src/dd/SceneLooks.cpp"

    def __init__(self, root: Path, dd: Path):
        self.root: Path = root
        self.dd: Path = dd

    def made(self, scratch: Path) -> dict[str, str]:
        """Each file as the installed driftdomain makes it now, by its path under the root."""
        ir = scratch / "driftdomain.ir.json"
        read = subprocess.run([str(self.dd), "read", str(self.root / self.DOMAIN)], capture_output=True, check=False)
        if read.returncode != 0:
            raise RuntimeError(f"dd read {self.DOMAIN} failed ({read.returncode}): {read.stderr.decode().strip()}")
        ir.write_bytes(read.stdout)
        looks = LookGenerator(json.loads(ir.read_text(encoding="utf-8")), "drift::dd", "drift/dd/SceneLooks.hpp", self.DOMAIN)
        return {self.LOOKS: looks.text()}

    def differing(self, made: dict[str, str]) -> list[str]:
        """The files whose checked-in copy is not, byte for byte, what was made."""
        out = []
        for rel, text in made.items():
            kept = self.root / rel
            if not kept.exists() or kept.read_bytes() != text.encode("utf-8"):
                out.append(rel)
        return out

    def write(self, made: dict[str, str]) -> None:
        for rel, text in made.items():
            (self.root / rel).parent.mkdir(parents=True, exist_ok=True)
            (self.root / rel).write_bytes(text.encode("utf-8"))

    @staticmethod
    def main(argv: list[str] | None = None) -> int:
        ap = argparse.ArgumentParser(prog="tools/regenerate.py", description=__doc__.split("\n\n", 1)[0])
        ap.add_argument("--write", action="store_true", help="write the files in place instead of comparing them")
        ap.add_argument("--root", type=Path, default=ROOT, help="the tree whose files are compared (default: this checkout)")
        ap.add_argument("--dd", type=Path, help="the dd command (default: the installed driftdomain's)")
        args = ap.parse_args(argv)
        dd = args.dd or Installed().dd()
        if not dd.exists():
            print(f"regenerate: skipped: no dd at {dd} (build it, or install driftdomain's wheel)", file=sys.stderr)
            return Regenerate.SKIP
        regenerate = Regenerate(args.root.resolve(), dd)
        with tempfile.TemporaryDirectory(prefix="dd-regenerate-") as scratch:
            try:
                made = regenerate.made(Path(scratch))
            except RuntimeError as failed:
                print(f"regenerate: {failed}", file=sys.stderr)
                return 1
        if args.write:
            regenerate.write(made)
            for rel in made:
                print(f"regenerate: wrote {rel}")
            return 0
        differing = regenerate.differing(made)
        for rel in differing:
            print(f"regenerate: {rel} differs from what {Regenerate.DOMAIN} generates: tools/regenerate.py --write", file=sys.stderr)
        if differing:
            return 1
        print(f"regenerate: {len(made)} file(s) up to date with {Regenerate.DOMAIN}")
        return 0


if __name__ == "__main__":
    sys.exit(Regenerate.main())
